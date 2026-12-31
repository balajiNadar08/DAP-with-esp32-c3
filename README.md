# DIY Portable MP3 Player

A compact, standalone MP3 player built using the ESP32-C3 Super Mini, featuring a TFT display, physical buttons, microSD music storage, and a DFPlayer Mini audio module.

**Status:** Prototype / In Development

## Features

- MP3 playback from a microSD card.
- 1.8-inch ST7735 TFT colour display.
- Physical tactile button controls.
- 3.5mm headphone audio output.
- Custom Now Playing interface.
- Portable, rechargeable battery-powered design (in progress).

## Hardware Components

| Component | Purpose |
|---|---|
| ESP32-C3 Super Mini | Main controller |
| DFPlayer Mini | Audio playback |
| ST7735 TFT (1.8inch) | Display |
| microSD Card | Music storage |
| Tactile Push Buttons | User controls |
| 3.5mm Audio Jack | Audio output |
| LiPo Battery | Power supply |
| TP4056 | Battery charging |
| MT3608 | Voltage boost |

## Pin Configuration

| ESP32-C3 GPIO | Component |
|---|---|
| GPIO 0 | DFPlayer TX |
| GPIO 1 | DFPlayer RX |
| GPIO 3 | TFT DC |
| GPIO 4 | TFT SCK |
| GPIO 5 | Previous |
| GPIO 6 | TFT MOSI |
| GPIO 7 | TFT CS |
| GPIO 10 | TFT RESET |
| GPIO 20 | Play/Pause |
| GPIO 21 | Next |

## Software & Libraries

- Arduino IDE
- C/C++
- Adafruit GFX
- Adafruit ST7735
- DFRobotDFPlayerMini
- ESP32 Arduino Core

## Music Storage

Format the microSD card using FAT32 and store MP3 files using four-digit filenames.

```text
microSD/
├── 0001.mp3
├── 0002.mp3
└── 0003.mp3
```

## Getting Started

1. Install the required libraries in Arduino IDE.
2. Install the ESP32 board package.
3. Connect the hardware according to the pin configuration.
4. Insert the prepared microSD card.
5. Select the ESP32-C3 board and correct COM port.
6. Upload the firmware.

## Development Roadmap

- [x] ESP32-C3 setup
- [x] TFT display integration
- [x] DFPlayer Mini integration
- [x] microSD music playback
- [x] Physical button controls
- [x] Audio noise reduction
- [ ] Improved Now Playing UI
- [ ] Track name display
- [ ] Volume control
- [ ] Repeat / loop functionality
- [ ] Battery integration
- [ ] Custom enclosure
- [ ] Built-in mini-game