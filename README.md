# 🎛️ ESP32 DipScreen

**ESP32 + 0.96" SSD1306 OLED: a 4‑way DIP switch selects 15 offline animated screens (U8g2, no Wi‑Fi).**

A small, offline birthday gift built with an **ESP32**, a **0.96" OLED** and a **4‑way DIP switch**.
Flip the switches to reveal **15 animated screens**: birthday wishes, a cake with candles you can "blow out", fireworks, a beating heart with an ECG line, a scrolling letter, and a hidden secret screen.

The screens are themed for a friend who is a **medical student and a painter**. Every name and message is in one settings file, so you can personalise it for anyone.

- 📴 **No Wi‑Fi or internet needed.** Power it from any USB charger or power bank.
- 🎚️ **16 switch combinations:** all OFF = display off, plus 15 screens.
- ✏️ **Easy to personalise:** set the name, letter, notes and secret message in [`config.h`](BirthdayBox/config.h).
- 🔌 **4 wires for the display, 5 for the switch.** No resistors or soldering needed on a breadboard.

---

## 🧰 Components

| Component | Qty | Notes | Buy |
|---|---|---|---|
| ESP32 DevKit V1 (ESP32‑WROOM‑32, 30‑pin) | 1 | Any ESP32 dev board works; pin positions may differ | [Amazon](https://link.amazon/B0i8HnmXH) |
| 0.96" OLED display, 128×64, I²C, 4‑pin (GME12864) | 1 | SSD1306 driver, I²C address `0x3C` | [Amazon](https://link.amazon/B02WcqjNs) |
| 4‑way DIP switch | 1 | Standard 8‑pin, 2.54 mm pitch | [Amazon](https://link.amazon/B0fXWJOUX) |
| Breadboard, small | 1–2 | The ESP32 is wide, so two small boards side by side work well | [Amazon](https://link.amazon/B01bsqKgR) |
| Breadboard, large *(alternative)* | 1 | One large board fits everything | [Amazon](https://link.amazon/B08uXMUHh) |
| Breadboard + jumper wire kit | 1 | Includes the ~10 jumper wires you need | [Amazon](https://link.amazon/B0eutt5s9) |
| Micro‑USB data cable | 1 | Must be a **data** cable, not charge‑only | — |
| USB charger or power bank | 1 | Powers the finished gift | — |

> *Disclosure: the Amazon links above are affiliate links. Buying through them supports this project at no extra cost to you.*

---

## 🔌 Circuit diagram

![Circuit diagram](docs/wiring.svg)

### OLED → ESP32

| OLED pin | ESP32 pin | Purpose |
|---|---|---|
| **GND** | **GND** | Ground |
| **VCC** | **3V3** | Power, 3.3 V (do **not** use VIN, which is 5 V) |
| **SCL** | **GPIO 22** (D22) | I²C clock |
| **SDA** | **GPIO 21** (D21) | I²C data |

> ⚠️ Go by the labels printed on your OLED. Some modules put VCC first and others put GND first.

### DIP switch → ESP32

A 4‑way DIP switch has **8 pins**, 4 on each side. Each switch connects the two pins directly opposite each other.

| DIP switch | One side → ESP32 | Other side → |
|---|---|---|
| Switch 1 | **GPIO 32** (D32) | GND |
| Switch 2 | **GPIO 33** (D33) | GND |
| Switch 3 | **GPIO 25** (D25) | GND |
| Switch 4 | **GPIO 26** (D26) | GND |

- Join the 4 "other side" pins together and run **one wire to GND**. The GND pin on the left side of the board is closest.
- **No resistors needed:** the code turns on the ESP32's internal pull‑up resistors.
- On a breadboard, place the DIP switch **across the centre gap** so its two rows of pins don't short together.
- **Why these pins?** GPIO 32, 33, 25 and 26 sit next to each other, have internal pull‑ups and don't affect booting. Avoid GPIO 34–39 (they have no pull‑ups) and GPIO 0, 2, 12 and 15 (they can stop the board from starting).

---

## 🎚️ How the DIP switch picks a screen

Each switch is one bit of a binary number: **SW1 = 1, SW2 = 2, SW3 = 4, SW4 = 8**. Add up the values of the switches that are ON.
A switch that is ON connects its pin to GND, which the code reads as `1`.

| # | Switches ON | Screen | What it shows |
|---|---|---|---|
| 0 | none | 💤 Off | Display off (the default) |
| 1 | 1 | 🎉 **Happy Birthday** | "Happy Birthday" with the name typing itself in, floating hearts, sparkles |
| 2 | 2 | 🎂 Cake | Flickering candles, "Make a wish!", then the candles blow out with smoke |
| 3 | 1+2 | 💓 Heartbeat | Pulsing heart synced to a live ECG line, "Stay healthy, Doc!" |
| 4 | 3 | 🩺 Future doctor | Stethoscope, "Dr. &lt;name&gt;", "MBBS loading… 99%" |
| 5 | 1+3 | 🖌️ Artist | A paint brush paints a 3‑band stroke, "you colour the world" |
| 6 | 2+3 | 🌀 Spirograph | Geometric art patterns drawing themselves |
| 7 | 1+2+3 | 📋 Doctor's notes | Funny med‑school lines ("Future doctor, current legend") |
| 8 | 4 | 🎆 Fireworks | Fireworks bursting, "Happy Birthday!" |
| 9 | 1+4 | 🏥 Patient monitor | Hospital monitor with ECG sweep, HR, "SpO2 100", "Fun MAX" |
| 10 | 2+4 | 🌌 Starry night | Van Gogh‑style swirling sky, moon, cypress, "shine on, &lt;name&gt;" |
| 11 | 1+2+4 | 💐 Compliments | "&lt;name&gt;, you are… brilliant / kind / talented…" |
| 12 | 3+4 | 💌 Letter | A birthday letter scrolling up like movie credits |
| 13 | 1+3+4 | 💊 Prescription | Rx from "Dr. &lt;name&gt;, MD": cake 3 slices/day, hugs unlimited, paint every Sunday… |
| 14 | 2+3+4 | ❤️ Painting a heart | A brush draws a heart outline, fills it, "painted for you" |
| 15 | all 4 | 🔐 **Secret** | A padlock opens and reveals a secret message |

> 💡 **Gift tip:** hand it over with all switches OFF and tell them to flip **switch 1** first. Screen 15 (all ON) is the hidden one, so let them discover it!

---

## 🛠️ Installation

### Option A: Arduino IDE (recommended for beginners)

1. **Install the Arduino IDE** from [arduino.cc/en/software](https://www.arduino.cc/en/software).
2. **Add ESP32 support:**
   - Go to **File → Preferences → Additional boards manager URLs** and paste:
     ```
     https://espressif.github.io/arduino-esp32/package_esp32_index.json
     ```
   - Go to **Tools → Board → Boards Manager**, search for **esp32** (by Espressif Systems) and click **Install**.
3. **Install the library:** go to **Tools → Manage Libraries**, search for **U8g2** (by olikraus) and click **Install**.
4. **Download this project:** use **Code → Download ZIP** on GitHub and unzip it, or run:
   ```bash
   git clone https://github.com/GloriousPancake/esp32-dipscreen.git
   ```
5. **Open** `BirthdayBox/BirthdayBox.ino`. `config.h` opens as a second tab.
6. **Personalise** `config.h`. At minimum, replace `<name>` with the birthday person's name (see **Personalising** below).
7. **Select the board and port:**
   - **Tools → Board → esp32 → ESP32 Dev Module**
   - **Tools → Port →** your ESP32's port (for example `COM3` on Windows or `/dev/ttyUSB0` on Linux)
8. Click **Upload (→)**. When it finishes, flip switch 1 ON. 🎉

### Option B: Arduino CLI

```bash
arduino-cli config add board_manager.additional_urls https://espressif.github.io/arduino-esp32/package_esp32_index.json
arduino-cli core update-index
arduino-cli core install esp32:esp32
arduino-cli lib install U8g2

# replace COM3 with your port
arduino-cli compile --fqbn esp32:esp32:esp32 --upload -p COM3 BirthdayBox
```

### USB driver

If no port shows up, install the driver for your board's USB chip:
[CP210x](https://www.silabs.com/developers/usb-to-uart-bridge-vcp-drivers) or [CH340](https://www.wch-ic.com/downloads/CH341SER_EXE.html).
You can see which chip it is printed on the small chip next to the USB port.

---

## ✏️ Personalising

Everything personal lives in [`BirthdayBox/config.h`](BirthdayBox/config.h):

| Setting | What it changes |
|---|---|
| `NAME` | The name shown on every screen. **Replace `<name>`.** |
| `DOCTOR_NOTES[]` | The lines on screen 7 (`\n` = new line, ~21 characters per line) |
| `COMPLIMENTS[]` | The words on screen 11 (keep each under ~12 characters) |
| `LETTER` | The letter on screen 12. It wraps automatically, and `\n` starts a new paragraph |
| `LETTER_SPEED` | Letter scroll speed in pixels per second |
| `SECRET_MESSAGE` | The hidden message on screen 15. One short line shows in large text |
| `OLED_SH1106` | Uncomment for 1.3" OLEDs with the SH1106 driver |
| `DIP1_PIN` … `DIP4_PIN` | Change these if you wire the switches to other GPIOs |

Not a medical student or painter? Swap the themed texts for their own hobbies. The animations work with any wording.

---

## 🖥️ Serial monitor

Open the serial monitor at **115200 baud**. Each time the switches change, it prints the new screen number:

```
Screen 0
Screen 1
Screen 5
```

This is the quickest way to check your DIP switch wiring: switches 1, 2, 3 and 4 on their own should print 1, 2, 4 and 8.

---

## 🩹 Troubleshooting

| Problem | Fix |
|---|---|
| Screen always black | With all switches OFF the display is meant to be off, so flip switch 1. If it stays black, check the OLED wiring (SDA → 21, SCL → 22, VCC → 3V3) |
| Wrong screen number | A switch is wired to the wrong GPIO. Check with the serial monitor (see above) |
| Every switch seems ON or reversed | The DIP switch is rotated 180°. Turn it round, or treat the other direction as ON |
| Screen flickers between two screens | A loose wire. Re‑seat the DIP switch and its GND wire |
| Garbled image or noise on one edge | It's an SH1106 display. Uncomment `#define OLED_SH1106` in `config.h` |
| Upload fails or no COM port | Install the CP210x/CH340 driver, use a data USB cable, and hold the **BOOT** button while the upload starts |
| `<name>` shows on the screen | You haven't set `NAME` in `config.h` yet 🙂 |

---

## 📁 Project structure

```
esp32-dipscreen/
├── BirthdayBox/
│   ├── BirthdayBox.ino   # all 15 screens, DIP switch reading, animations
│   └── config.h          # name, messages, pins: personalise here
├── docs/
│   └── wiring.svg        # circuit diagram
├── .gitignore
└── README.md
```

### How the code works

- **`readDip()`** reads the 4 switches (with internal pull‑ups) into a number from 0 to 15. A change only counts once it has been steady for 60 ms, which filters out switch bounce.
- **Screen 0** puts the OLED into power‑save mode. Any other number wakes it and resets that screen's animation timer.
- **Each screen** is one function, `scrXxx(t)`, where `t` is the number of milliseconds since the screen was selected. Every animation is calculated from `t`, so there are no blocking delays.
- **Drawing** uses the [U8g2](https://github.com/olikraus/u8g2) full‑frame buffer, sent over I²C at 400 kHz for smooth animation.

---

## 💡 Ideas for next steps

- [ ] Add a battery (LiPo + TP4056 charger) and a 3D‑printed case
- [ ] Add a buzzer that plays "Happy Birthday" on screen 1
- [ ] Use a real photo: convert it to a 128×64 bitmap with [image2cpp](https://javl.github.io/image2cpp/)
- [ ] Add a push button to cycle through the screens as an alternative to the DIP switch

---

## 🙏 Credits

- [U8g2](https://github.com/olikraus/u8g2), the monochrome display library by olikraus
- [Arduino core for ESP32](https://github.com/espressif/arduino-esp32) by Espressif

Made with ❤️ as a birthday gift.
