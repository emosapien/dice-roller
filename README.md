# Dice Roller

A tabletop dice roller built on the ESP32-C3 Super Mini with a 2.0" TFT display and rotary encoder. Roll virtual dice with animated visuals on a compact handheld device.

## Table of Contents

- [Features](#features)
- [Hardware](#hardware)
- [Pin Mapping](#pin-mapping)
- [Breadboard Prototype](#breadboard-prototype)
- [Flashing & Setup](#flashing--setup)
- [Project Structure](#project-structure)

---

## Features

- Roll dice using the encoder button or K0 button
- Rotary encoder to select dice type (d4, d6, d8, d10, d12, d20, d100)
- Animated roll visualization on the TFT display
- Double-buffered sprite rendering (flicker-free)
- Heartbeat LED on GPIO 8

---

## Hardware

### Bill of Materials

| Component | Model | Spec |
|-----------|-------|------|
| MCU | ESP32-C3 Super Mini | RISC-V, 160MHz, 400KB SRAM, WiFi/BLE |
| Display Module | baishundianzi 2.0" TFT + EC11 | ST7789, 320x240 RGB, SPI, 65x42mm |
| Input | EC11 Rotary Encoder (on display PCB) | Quadrature A/B + Push button |
| Extra Button | K0 (on display PCB) | Momentary switch |

### Display Module PCB

The display and encoder are integrated on a single 65mm x 42mm PCB (baishundianzi 2.0-inch model). The PCB exposes a single 12-pin header:

```
GND | VDD | SCL | SDA | RES | DC | CS | BLK | A | B | PUSH | K0
```

- **BLK** is fully enabled by default on the PCB — can be left unconnected if no brightness control is needed
- **K0** is an independent momentary button on the PCB (labeled KEY0)

### ESP32-C3 Super Mini Pinout

```
              ┌─────────┐
              │  USB-C  │
      GPIO5 ──┤ o     o ├── 5V
      GPIO6 ──┤ o     o ├── GND
      GPIO7 ──┤ o     o ├── 3V3
 (LED) GPIO8 ──┤ o     o ├── GPIO4
(BOOT) GPIO9 ──┤ o     o ├── GPIO3
     GPIO10 ──┤ o     o ├── GPIO2
     GPIO20 ──┤ o     o ├── GPIO1
     GPIO21 ──┤ o     o ├── GPIO0
              └─────────┘
```

### Strapping Pin Warning

GPIO 2 (encoder push) and GPIO 9 (K0 button) are strapping pins. If either is held LOW during power-on or USB plug-in, the board enters download mode (black screen). Press reset or re-plug to recover.

---

## Pin Mapping

### Complete Wiring Reference

| Signal | ESP32 GPIO | PCB Pin | Function |
|--------|-----------|---------|----------|
| SPI Clock | 4 | SCL | TFT display clock |
| SPI MOSI | 6 | SDA | TFT display data |
| TFT Reset | 3 | RES | Display reset |
| TFT DC | 5 | DC | Data/command select |
| TFT CS | 7 | CS | Chip select (active LOW) |
| Backlight | 10 | BLK | Display backlight (PWM capable) |
| Encoder A | 1 | A | Rotary encoder phase A |
| Encoder B | 0 | B | Rotary encoder phase B |
| Encoder Push | 2 | PUSH | Encoder button (strapping pin) |
| K0 Button | 9 | K0 | Extra button (strapping pin) |
| Onboard LED | 8 | — | Blue LED, active LOW |

---

## Breadboard Prototype

### Parts List

- 1x 400-pin half-size breadboard (30 rows)
- 1x ESP32-C3 Super Mini
- 1x baishundianzi 2.0" TFT+EC11 display module (12-pin header)
- 9x jumper wires

### Layout Diagram

The ESP32-C3 straddles the center gap at the top of the breadboard with USB-C hanging off the top edge. Power and ground pins are on the right side. The display module header plugs into the lower rows.

```
        (-)  (a)(b)(c)(d)(e)  (f)(g)(h)(i)(j)  (+)
         ═══════════════════════════════════════════
  Row 1  ─ ─  ─── ESP32-C3 Super Mini ─────────  ─ ─    ← USB-C hangs off top edge
  Row 2  ─ ─  [GP5] . . . .  [ 5V] . . . .     ─ ─
  Row 3  ─ ─  [GP6] . . . .  [GND] . . ─┐►     (-)    GND → (-) rail
  Row 4  ─ ─  [GP7] . . . .  [3V3] . . ─┘►     (+)    3V3 → (+) rail
  Row 5  ─ ─  [GP8] . . . .  [GP4] . . . .     ─ ─
  Row 6  ─ ─  [GP9] . . . .  [GP3] . . . .     ─ ─
  Row 7  ─ ─  [G10] . . . .  [GP2] . . . .     ─ ─
  Row 8  ─ ─  [G20] . . . .  [GP1] . . . .     ─ ─
  Row 9  ─ ─  [G21] . . . .  [GP0] . . . .     ─ ─
         ═══════════════════════════════════════════
  Row 10 ─ ─  . . . . . . .  . . . . . . .     ─ ─    (spacer)
         ─────────────────────────────────────────────
         ── Display PCB (12-pin header) ──────────────
  Row 12 ─ ─  [GND] . ◄─────────────────────────(-)    → GND rail
  Row 13 ─ ─  [VDD] . ◄─────────────────────────(+)    → 3V3 rail
  Row 14 ─ ─  [SCL] . ──── wire to row 5 (g) ── ─ ─    → ESP GPIO4
  Row 15 ─ ─  [SDA] . ──── wire to row 3 (a) ── ─ ─    → ESP GPIO6
  Row 16 ─ ─  [RES] . ──── wire to row 6 (g) ── ─ ─    → ESP GPIO3
  Row 17 ─ ─  [DC ] . ──── wire to row 2 (a) ── ─ ─    → ESP GPIO5
  Row 18 ─ ─  [CS ] . ──── wire to row 4 (a) ── ─ ─    → ESP GPIO7
  Row 19 ─ ─  [BLK] . ──── wire to row 7 (a) ── ─ ─    → ESP GPIO10
  Row 20 ─ ─  [A  ] . ──── wire to row 8 (g) ── ─ ─    → ESP GPIO1
  Row 21 ─ ─  [B  ] . ──── wire to row 9 (g) ── ─ ─    → ESP GPIO0
  Row 22 ─ ─  [PSH] . ──── wire to row 7 (g) ── ─ ─    → ESP GPIO2
  Row 23 ─ ─  [K0 ] . ──── wire to row 6 (a) ── ─ ─    → ESP GPIO9
         ═══════════════════════════════════════════
```

**Reading the diagram:** The ESP32's left pins (cols a-e) are GPIO5-GPIO21. Its right pins (cols f-j) are 5V, GND, 3V3, GPIO4-GPIO0. Jumper wires connect to free columns on the same row as the target GPIO — use cols a-d for left-side pins, cols g-j for right-side pins.

### Wiring Summary

**Power (2 wires)**

| Wire | From | To | Color |
|------|------|----|-------|
| GND | ESP row 3 col i | (-) rail | Black |
| 3V3 | ESP row 4 col i | (+) rail | Red |

**Display SPI (5 wires)**

| Wire | From | To | Color |
|------|------|----|-------|
| SCL | Display row 14 | ESP row 5 col g (GPIO4) | Yellow |
| SDA | Display row 15 | ESP row 3 col a (GPIO6) | Blue |
| RES | Display row 16 | ESP row 6 col g (GPIO3) | White |
| DC | Display row 17 | ESP row 2 col a (GPIO5) | Green |
| CS | Display row 18 | ESP row 4 col a (GPIO7) | Orange |

**Display Controls (5 wires)**

| Wire | From | To | Color |
|------|------|----|-------|
| BLK | Display row 19 | ESP row 7 col a (GPIO10) | Purple |
| A | Display row 20 | ESP row 8 col g (GPIO1) | Gray |
| B | Display row 21 | ESP row 9 col g (GPIO0) | Gray |
| PUSH | Display row 22 | ESP row 7 col g (GPIO2) | Brown |
| K0 | Display row 23 | ESP row 6 col a (GPIO9) | Brown |

**Display Power (2 wires)**

| Wire | From | To | Color |
|------|------|----|-------|
| GND | Display row 12 | (-) rail | Black |
| VDD | Display row 13 | (+) rail | Red |

### Assembly Steps

1. **Seat the ESP32-C3** straddling the center gap at the top of the breadboard. USB-C should hang off the top edge so you can plug in without removing the board.

2. **Wire power first.** Run GND (row 3, right side) to the (-) rail and 3V3 (row 4, right side) to the (+) rail.

3. **Wire the display SPI lines** (5 wires: SCL, SDA, RES, DC, CS) and display power (GND, VDD). Verify you get the boot splash on screen.

4. **Wire the display controls last** (BLK, A, B, PUSH, K0). Test the encoder and buttons after connecting.

5. **Strapping pin warning:** Do not hold the encoder button (GPIO2) or K0 (GPIO9) while plugging in USB or pressing reset — this forces the ESP into download mode.

---

## Flashing & Setup

### Arduino IDE

1. Open `arduino/DiceRoller/DiceRoller.ino`
2. Install libraries via Library Manager: **TFT_eSPI**, **RotaryEncoder**
3. Edit TFT_eSPI `User_Setup.h` (see header comment in .ino file for exact values)
4. Select board **ESP32C3 Dev Module**, enable **USB CDC On Boot**, set **Flash Mode: DIO**, set **JTAG Adapter: Integrated USB JTAG**
5. Upload

---

## Project Structure

```
dice-roller/
├── arduino/
│   └── DiceRoller/
│       └── DiceRoller.ino       # Arduino IDE sketch
├── CLAUDE.md                    # Project rules and conventions
├── README.md                    # This file
└── .gitignore
```

---

## License

This project is open source. Feel free to use, modify, and share.
