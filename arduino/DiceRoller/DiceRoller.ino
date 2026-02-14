/*
 * Dice Roller v2 — ESP32-C3 Super Mini TFT + Encoder
 * Board: "ESP32C3 Dev Module"
 *
 * IDE Settings: USB CDC On Boot: Enabled, Flash Mode: DIO, JTAG: Integrated USB JTAG
 *
 * --- PIN MAPPING (ESP32-C3 Super Mini -> baishundianzi 2.0" TFT+EC11 PCB) ---
 *
 * PCB Header: GND | VDD | SCL | SDA | RES | DC | CS | BLK | A | B | PUSH | K0
 * ESP32 GPIO:  -     3V3    4     6     3     5    7    10    1   0    2      9
 *
 * [Onboard LED]     GPIO 8 (Active LOW)
 *
 * GPIO 2 (PUSH) and GPIO 9 (K0) are strapping pins.
 * Holding either LOW during power-on enters download mode (black screen).
 *
 * --- REQUIRED LIBRARIES (install via Library Manager) ---
 * - TFT_eSPI by Bodmer         (configure User_Setup.h — see below)
 * - RotaryEncoder by Matthias Hertel
 *
 * --- TFT_eSPI User_Setup.h CHANGES REQUIRED ---
 * You must edit the TFT_eSPI User_Setup.h file (in the library folder) with:
 *
 *   #define ST7789_DRIVER
 *   #define TFT_WIDTH  240
 *   #define TFT_HEIGHT 320
 *   #define TFT_MOSI   6
 *   #define TFT_SCLK   4
 *   #define TFT_CS     7
 *   #define TFT_DC     5
 *   #define TFT_RST    3
 *   #define SPI_FREQUENCY  40000000
 *
 * Comment out any other driver defines (ILI9341, ST7735, etc.)
 */

#include <SPI.h>
#include <TFT_eSPI.h>
#include <RotaryEncoder.h>

// --- Pin Definitions ---
#define PIN_ENC_A     1
#define PIN_ENC_B     0
#define PIN_ENC_BTN   2
#define PIN_K0        9
#define PIN_LED       8
#define PIN_TFT_BL    10

// --- Display Constants ---
#define SCREEN_W      320
#define SCREEN_H      240

// --- Colors (RGB565) ---
#define C_BG          0x0000  // Black
#define C_TEXT        0xFFFF  // White
#define C_DIM         0x7BEF  // Gray
#define C_ACCENT      0x03EF  // Cyan
#define C_HIGHLIGHT   0xFFE0  // Yellow
#define C_CRIT20      0x07E0  // Green (nat 20)
#define C_CRIT1       0xF800  // Red (nat 1)
#define C_BAR_SEL     0x03EF  // Cyan (selected dice in top bar)
#define C_MODE_ADV    0x07E0  // Green
#define C_MODE_DIS    0xF800  // Red
#define C_MODE_NRM    0x7BEF  // Gray

// --- Timing ---
#define DEBOUNCE_MS       30
#define LONG_PRESS_MS     500
#define ANIM_FRAME_MS     80
#define ANIM_FRAMES       5
#define CRIT_FLASH_MS     600
#define RENDER_INTERVAL   50

// --- Objects ---
TFT_eSPI tft = TFT_eSPI();
TFT_eSprite spr = TFT_eSprite(&tft);
RotaryEncoder encoder(PIN_ENC_A, PIN_ENC_B, RotaryEncoder::LatchMode::TWO03);

// --- Dice Menu ---
const int DICE_COUNT = 7;
const int diceTypes[DICE_COUNT] = {2, 4, 6, 8, 10, 12, 20};
int diceIndex = 6;  // Start on d20

// --- Roll Modes ---
enum RollMode { MODE_NORMAL, MODE_ADV, MODE_DIS };
RollMode rollMode = MODE_NORMAL;

// --- Screen State ---
enum ScreenState { SCREEN_MAIN, SCREEN_HISTORY };
ScreenState screen = SCREEN_MAIN;

// --- Roll Animation State Machine ---
enum AnimState { ANIM_IDLE, ANIM_ROLLING, ANIM_CRIT_FLASH };
AnimState animState = ANIM_IDLE;
unsigned long animStartMs = 0;
int animFrame = 0;
int animRandDisplay = 0;  // Random number shown during animation

// --- Roll Result ---
int lastResult = 0;
int lastR1 = 0, lastR2 = 0;  // For ADV/DIS display
bool hasCrit = false;         // Nat 1 or nat 20
bool critIs20 = false;        // true = nat 20, false = nat 1
unsigned long critFlashStart = 0;

// --- History (Circular Buffer) ---
struct RollRecord {
  int diceType;
  int result;
  RollMode mode;
};
RollRecord history[5];
int historyHead = 0;
int historyCount = 0;

// --- Input State ---
int lastEncPos = 6;
bool encBtnDown = false;
unsigned long encBtnDownMs = 0;
unsigned long lastEncBtnChange = 0;
bool k0BtnDown = false;
unsigned long k0BtnDownMs = 0;
unsigned long lastK0BtnChange = 0;

// --- LED Heartbeat ---
bool ledState = false;
unsigned long lastBlink = 0;

// --- Render ---
unsigned long lastRender = 0;
bool needsRedraw = true;

// --- Text Buffer ---
char buf[64];

// --- Forward Declarations ---
void drawMainScreen();
void drawHistoryScreen();
void startRollAnimation();
void updateAnimation();
void finishRoll();
void addToHistory(int diceType, int result, RollMode mode);
void cycleMode();

void setup() {
  Serial.begin(115200);
  delay(2000);  // USB CDC enumeration time

  // GPIO
  pinMode(PIN_TFT_BL, OUTPUT);
  digitalWrite(PIN_TFT_BL, HIGH);
  pinMode(PIN_LED, OUTPUT);
  digitalWrite(PIN_LED, LOW);
  pinMode(PIN_ENC_BTN, INPUT_PULLUP);
  pinMode(PIN_K0, INPUT_PULLUP);

  // Display
  tft.init();
  tft.setRotation(1);
  tft.fillScreen(C_BG);
  spr.createSprite(SCREEN_W, SCREEN_H);

  // Boot splash
  tft.setTextDatum(MC_DATUM);
  tft.setTextColor(C_TEXT, C_BG);
  tft.drawString("Dice Roller v2", SCREEN_W / 2, SCREEN_H / 2, 4);

  // Sync encoder position to starting dice index
  encoder.setPosition(diceIndex);
  lastEncPos = diceIndex;

  Serial.println(F("Dice Roller v2 booted"));
}

void loop() {
  unsigned long now = millis();

  // --- Heartbeat LED ---
  if (now - lastBlink >= 1000) {
    lastBlink = now;
    ledState = !ledState;
    digitalWrite(PIN_LED, ledState ? LOW : HIGH);
  }

  // --- Encoder rotation (dice selection, main screen only) ---
  encoder.tick();
  int newPos = encoder.getPosition();
  if (screen == SCREEN_MAIN && animState == ANIM_IDLE) {
    // Wrap around
    if (newPos < 0) {
      newPos = DICE_COUNT - 1;
      encoder.setPosition(newPos);
    } else if (newPos >= DICE_COUNT) {
      newPos = 0;
      encoder.setPosition(newPos);
    }
    if (newPos != lastEncPos) {
      diceIndex = newPos;
      lastEncPos = newPos;
      needsRedraw = true;
    }
  } else {
    // Keep encoder synced when not on main screen
    if (newPos != lastEncPos) {
      encoder.setPosition(lastEncPos);
    }
  }

  // --- Encoder button (push to roll) ---
  bool encBtn = !digitalRead(PIN_ENC_BTN);
  if (encBtn != encBtnDown && (now - lastEncBtnChange >= DEBOUNCE_MS)) {
    lastEncBtnChange = now;
    if (encBtn && !encBtnDown) {
      // Press
      encBtnDownMs = now;
    } else if (!encBtn && encBtnDown) {
      // Release
      if (screen == SCREEN_MAIN && animState == ANIM_IDLE) {
        startRollAnimation();
      }
    }
    encBtnDown = encBtn;
  }

  // --- K0 button (short: cycle mode, long: toggle history) ---
  bool k0Btn = !digitalRead(PIN_K0);
  if (k0Btn != k0BtnDown && (now - lastK0BtnChange >= DEBOUNCE_MS)) {
    lastK0BtnChange = now;
    if (k0Btn && !k0BtnDown) {
      // Press
      k0BtnDownMs = now;
    } else if (!k0Btn && k0BtnDown) {
      // Release
      unsigned long held = now - k0BtnDownMs;
      if (held < LONG_PRESS_MS) {
        // Short press: cycle mode (main) or go back (history)
        if (screen == SCREEN_MAIN && animState == ANIM_IDLE) {
          cycleMode();
        } else if (screen == SCREEN_HISTORY) {
          screen = SCREEN_MAIN;
        }
      } else {
        // Long press: toggle history
        if (animState == ANIM_IDLE) {
          screen = (screen == SCREEN_MAIN) ? SCREEN_HISTORY : SCREEN_MAIN;
        }
      }
      needsRedraw = true;
    }
    k0BtnDown = k0Btn;
  }

  // --- Animation state machine ---
  if (animState != ANIM_IDLE) {
    updateAnimation();
  }

  // --- Crit flash timeout ---
  if (animState == ANIM_CRIT_FLASH && (now - critFlashStart >= CRIT_FLASH_MS)) {
    animState = ANIM_IDLE;
    needsRedraw = true;
  }

  // --- Render ---
  if (now - lastRender >= RENDER_INTERVAL) {
    lastRender = now;
    if (needsRedraw || animState != ANIM_IDLE) {
      spr.fillSprite(C_BG);
      if (screen == SCREEN_MAIN) drawMainScreen();
      else drawHistoryScreen();
      spr.pushSprite(0, 0);
      needsRedraw = false;
    }
  }
}

// ============================================================
// ANIMATION
// ============================================================

void startRollAnimation() {
  animState = ANIM_ROLLING;
  animStartMs = millis();
  animFrame = 0;
  hasCrit = false;
}

void updateAnimation() {
  if (animState != ANIM_ROLLING) return;

  unsigned long elapsed = millis() - animStartMs;
  int frame = elapsed / ANIM_FRAME_MS;

  if (frame >= ANIM_FRAMES) {
    finishRoll();
    return;
  }

  if (frame != animFrame) {
    animFrame = frame;
    animRandDisplay = (esp_random() % diceTypes[diceIndex]) + 1;
    needsRedraw = true;
  }
}

void finishRoll() {
  int diceMax = diceTypes[diceIndex];
  int r1 = (esp_random() % diceMax) + 1;
  int r2 = (esp_random() % diceMax) + 1;
  int result;

  if (rollMode == MODE_ADV) {
    result = (r1 > r2) ? r1 : r2;
  } else if (rollMode == MODE_DIS) {
    result = (r1 < r2) ? r1 : r2;
  } else {
    result = r1;
  }

  lastResult = result;
  lastR1 = r1;
  lastR2 = r2;

  addToHistory(diceMax, result, rollMode);

  // Check for crit on d20
  if (diceMax == 20 && (result == 1 || result == 20)) {
    hasCrit = true;
    critIs20 = (result == 20);
    critFlashStart = millis();
    animState = ANIM_CRIT_FLASH;
  } else {
    hasCrit = false;
    animState = ANIM_IDLE;
  }

  needsRedraw = true;

  snprintf(buf, sizeof(buf), "Rolled D%d: %d", diceMax, result);
  Serial.println(buf);
}

void addToHistory(int diceType, int result, RollMode mode) {
  history[historyHead].diceType = diceType;
  history[historyHead].result = result;
  history[historyHead].mode = mode;
  historyHead = (historyHead + 1) % 5;
  if (historyCount < 5) historyCount++;
}

void cycleMode() {
  if (rollMode == MODE_NORMAL) rollMode = MODE_ADV;
  else if (rollMode == MODE_ADV) rollMode = MODE_DIS;
  else rollMode = MODE_NORMAL;
  needsRedraw = true;
}

// ============================================================
// DRAWING — MAIN SCREEN
// ============================================================

void drawMainScreen() {
  // --- Top bar: dice type selector ---
  int barY = 0;
  int barH = 28;
  spr.drawLine(0, barH, SCREEN_W, barH, C_DIM);

  const char* labels[] = {"d2", "d4", "d6", "d8", "d10", "d12", "d20"};
  int totalW = 0;
  int labelWidths[DICE_COUNT];
  for (int i = 0; i < DICE_COUNT; i++) {
    labelWidths[i] = spr.textWidth(labels[i], 2) + 12;
    totalW += labelWidths[i];
  }
  int gap = (SCREEN_W - totalW) / (DICE_COUNT + 1);
  int x = gap;

  for (int i = 0; i < DICE_COUNT; i++) {
    int w = labelWidths[i];
    int cy = barH / 2;

    if (i == diceIndex) {
      spr.fillRoundRect(x - 2, 3, w + 4, barH - 6, 4, C_BAR_SEL);
      spr.setTextColor(C_BG, C_BAR_SEL);
    } else {
      spr.setTextColor(C_DIM, C_BG);
    }
    spr.setTextDatum(MC_DATUM);
    spr.drawString(labels[i], x + w / 2, cy, 2);
    x += w + gap;
  }

  // --- Center area ---
  int centerY = 80;

  // Dice type label
  snprintf(buf, sizeof(buf), "D%d", diceTypes[diceIndex]);
  spr.setTextDatum(MC_DATUM);
  spr.setTextColor(C_ACCENT, C_BG);
  spr.drawString(buf, SCREEN_W / 2, centerY, 4);

  // Result or animation
  if (animState == ANIM_ROLLING) {
    // Show jittering random number
    snprintf(buf, sizeof(buf), "%d", animRandDisplay);
    spr.setTextColor(C_HIGHLIGHT, C_BG);
    int jx = SCREEN_W / 2 + (esp_random() % 5) - 2;
    int jy = centerY + 50 + (esp_random() % 5) - 2;
    spr.setTextDatum(MC_DATUM);
    spr.drawString(buf, jx, jy, 6);
  } else if (lastResult > 0) {
    // Show final result
    snprintf(buf, sizeof(buf), "%d", lastResult);

    uint16_t resultColor = C_TEXT;
    if (hasCrit && animState == ANIM_CRIT_FLASH) {
      // Flash effect: alternate color
      bool flashOn = ((millis() - critFlashStart) / 100) % 2 == 0;
      if (critIs20) {
        resultColor = flashOn ? C_CRIT20 : C_TEXT;
      } else {
        resultColor = flashOn ? C_CRIT1 : C_TEXT;
      }
    } else if (hasCrit) {
      resultColor = critIs20 ? C_CRIT20 : C_CRIT1;
    }

    spr.setTextColor(resultColor, C_BG);
    spr.setTextDatum(MC_DATUM);
    spr.drawString(buf, SCREEN_W / 2, centerY + 50, 6);

    // Crit label
    if (hasCrit) {
      spr.setTextColor(resultColor, C_BG);
      spr.setTextDatum(MC_DATUM);
      spr.drawString(critIs20 ? "NAT 20!" : "NAT 1!", SCREEN_W / 2, centerY + 85, 2);
    }

    // Show both rolls for ADV/DIS
    if (rollMode != MODE_NORMAL) {
      spr.setTextColor(C_DIM, C_BG);
      spr.setTextDatum(MC_DATUM);
      snprintf(buf, sizeof(buf), "Rolled %d and %d", lastR1, lastR2);
      spr.drawString(buf, SCREEN_W / 2, centerY + 85 + (hasCrit ? 18 : 0), 2);
    }
  }

  // --- Bottom-left: mode indicator ---
  int footerY = SCREEN_H - 22;
  spr.setTextDatum(BL_DATUM);
  uint16_t modeColor;
  const char* modeLabel;
  if (rollMode == MODE_ADV) {
    modeColor = C_MODE_ADV;
    modeLabel = "ADVANTAGE";
  } else if (rollMode == MODE_DIS) {
    modeColor = C_MODE_DIS;
    modeLabel = "DISADVANTAGE";
  } else {
    modeColor = C_MODE_NRM;
    modeLabel = "NORMAL";
  }
  spr.setTextColor(modeColor, C_BG);
  spr.drawString(modeLabel, 8, footerY, 2);

  // --- Bottom: hint bar ---
  spr.setTextDatum(BC_DATUM);
  spr.setTextColor(C_DIM, C_BG);
  spr.drawString("[Turn] Dice  [Push] Roll  [K0] Mode", SCREEN_W / 2, SCREEN_H - 4, 1);
}

// ============================================================
// DRAWING — HISTORY SCREEN
// ============================================================

void drawHistoryScreen() {
  // Title
  spr.setTextDatum(MC_DATUM);
  spr.setTextColor(C_ACCENT, C_BG);
  spr.drawString("ROLL HISTORY", SCREEN_W / 2, 16, 4);
  spr.drawLine(20, 34, SCREEN_W - 20, 34, C_DIM);

  if (historyCount == 0) {
    spr.setTextDatum(MC_DATUM);
    spr.setTextColor(C_DIM, C_BG);
    spr.drawString("No rolls yet.", SCREEN_W / 2, SCREEN_H / 2, 2);
  } else {
    int y = 48;
    int lineH = 32;

    for (int i = 0; i < historyCount; i++) {
      int idx = (historyHead - 1 - i + 5) % 5;

      // Roll number
      spr.setTextDatum(TL_DATUM);
      spr.setTextColor(C_DIM, C_BG);
      snprintf(buf, sizeof(buf), "%d.", i + 1);
      spr.drawString(buf, 20, y, 2);

      // Dice type
      spr.setTextColor(C_ACCENT, C_BG);
      snprintf(buf, sizeof(buf), "D%d", history[idx].diceType);
      spr.drawString(buf, 50, y, 2);

      // Result
      spr.setTextColor(C_TEXT, C_BG);
      snprintf(buf, sizeof(buf), "%d", history[idx].result);
      spr.drawString(buf, 110, y, 4);

      // Mode annotation
      if (history[idx].mode != MODE_NORMAL) {
        spr.setTextColor(history[idx].mode == MODE_ADV ? C_MODE_ADV : C_MODE_DIS, C_BG);
        spr.drawString(history[idx].mode == MODE_ADV ? "ADV" : "DIS", 200, y, 2);
      }

      y += lineH;
    }
  }

  // Footer
  spr.setTextDatum(BC_DATUM);
  spr.setTextColor(C_DIM, C_BG);
  spr.drawString("[K0] Back  [Hold K0] Main", SCREEN_W / 2, SCREEN_H - 4, 1);
}
