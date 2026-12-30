# Pixel Pet

An interactive desktop companion built with an ESP32-S3, an 8×8 RGB LED matrix and a QMI8658 accelerometer.

Pixel Pet reacts to movement with facial expressions, displays a dog face or an encouraging message, and falls asleep when left alone. I built this project to learn embedded C++ and get hands-on experience with microcontrollers, sensors and LED graphics.

## Features

| Interaction | Response |
| --- | --- |
| Idle | Smiles and blinks every 3 seconds. |
| Light shake | Shows a surprised face for 2 seconds. |
| Strong shake | Shows an alarmed face for 3 seconds. |
| Right tilt | Cycles through Pet → Dog → Support → Pet. |
| 15 minutes without activity | Falls asleep in any display mode. |
| Movement while asleep | Wakes up and restores the active mode. |

A strong shake takes priority over a light shake. Holding a right tilt does not repeatedly switch modes: the device must return to a neutral position before the next tilt is accepted.

In Support mode, the message `YOU'RE ENOUGH` scrolls across the matrix.

## Hardware

- ESP32-S3 development board with an 8×8 RGB NeoPixel-compatible matrix
- QMI8658 accelerometer
- USB-C data cable

The firmware was tested with the following pin configuration:

| Component | Signal | GPIO |
| --- | --- | --- |
| LED matrix | Data | 14 |
| QMI8658 | I²C SDA | 11 |
| QMI8658 | I²C SCL | 12 |

The accelerometer uses I²C address `0x6B`. The physical pixel mapping and RGB color order are specific to the tested board.

## Getting started

1. Install Arduino IDE and the ESP32 board package by Espressif Systems.
2. Install **Adafruit NeoPixel** from the Arduino Library Manager. The `Wire` library is included with the ESP32 board package.
3. Download or clone this repository.
4. Open `PixelPet/PixelPet.ino` in Arduino IDE.
5. Connect the board using a USB-C data cable.
6. Select **ESP32S3 Dev Module** and the corresponding serial port.
7. Click **Upload**.

The pet should display a smiling face on startup. The Serial Monitor at 115200 baud reports sensor initialization and changes in the pet's state.

## Project structure

```text
PixelPet/
├── PixelPet.ino   # Main firmware and application logic
├── Sprites.h      # 8×8 facial expressions
└── Font5x7.h      # Bitmap alphabet and punctuation
```

The implementation includes:

- Coordinate-based pixel drawing and custom bitmap graphics.
- A 5×7 bitmap font and non-blocking text scrolling.
- Direct I²C register access and six-byte accelerometer reads.
- Motion classification, activity detection and confirmed tilt gestures.
- A pet state machine with independent display modes and `millis()`-based timers.

## Testing

Version 1.0 was manually tested on the physical ESP32-S3 board. All nine final regression checks passed:

- [x] Startup and happy face
- [x] Periodic blinking
- [x] Light shake
- [x] Strong shake
- [x] Display mode cycling
- [x] Scrolling support message
- [x] Sleep after 15 minutes of inactivity
- [x] Wake-up on interaction
- [x] Power cycle

The sleep state is a visual and behavioral mode, not the ESP32 hardware deep-sleep mode.

## Project status

**v1.0 — firmware complete and tested.**

Developed as a personal learning project in embedded programming.
