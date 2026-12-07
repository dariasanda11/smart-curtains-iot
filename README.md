# Smart Curtains

IoT curtains you can control from anywhere: an **ESP32** drives two motors, reads a **light sensor** and stays in sync, in real time, with a **web dashboard** through **Firebase Realtime Database**.

## Demo

<table>
<tr>
<td align="center" valign="top"><img src="media/demo-dashboard.gif" alt="Opening and closing the curtains from the web dashboard" width="360"><br><em>Control from the dashboard: the curtains on the model move.</em><br><a href="media/demo1.mp4">▶ full video</a></td>
<td align="center" valign="top"><img src="media/demo-light-sensor.gif" alt="Adaptive mode reacting to light" width="220"><br><em>Adaptive mode: the curtains react to the light level.</em><br><a href="media/demo2.mp4">▶ full video</a></td>
</tr>
</table>

<p align="center"><img src="media/breadboard.jpg" alt="Smart Curtains circuit: ESP32, motor driver, power module and light sensor" width="520"></p>
<p align="center"><em>The circuit: ESP32, dual H-bridge motor driver, breadboard power module and LDR light sensor.</em></p>

## What it does

- **Open / close from the browser.** Press a button on the dashboard and the curtains move within about a second.
- **Schedules.** Add rules such as "07:30 → Open" or "22:00 → Close". The ESP32 syncs its clock over NTP (Romania time zone, with daylight saving) and runs them.
- **Adaptive mode.** A light sensor (LDR) measures ambient light. When adaptive mode is on, the curtains open or close by themselves around a threshold you set with a slider. A small dead band keeps them from flapping back and forth.
- **Live feedback.** The current light level and curtain status are pushed back to the dashboard, so it always shows the real state of the device.

## How it works

```
 ┌──────────────┐        ┌──────────────────────────┐        ┌───────────────────┐
 │ Web dashboard│◀──────▶│ Firebase Realtime DB     │◀──────▶│ ESP32             │
 │ (HTML/CSS/JS)│  live  │ curtainStatus            │  WiFi  │ 2 × DC motors     │
 │              │  sync  │ adaptiveMode, luxThreshold│       │ LDR light sensor  │
 │              │        │ rules, sensor/currentLight│       │ NTP clock         │
 └──────────────┘        └──────────────────────────┘        └───────────────────┘
```

| Database key | Written by | Meaning |
|---|---|---|
| `curtainStatus` | dashboard and ESP32 | `"OPEN"` or `"CLOSED"` |
| `adaptiveMode` | dashboard | turns light-based automation on or off |
| `luxThreshold` | dashboard | light threshold, 0–100 % |
| `rules/{id}` | dashboard | `{ time: "HH:MM", action: "Open" \| "Close" }` |
| `sensor/currentLight` | ESP32 | current light level, 0–100 % |

## Hardware

| Component | ESP32 pins |
|---|---|
| Motor 1 (through an H-bridge driver) | GPIO 17, GPIO 16 |
| Motor 2 (through an H-bridge driver) | GPIO 19, GPIO 18 |
| LDR light sensor (voltage divider) | GPIO 34 (analog) |

**Parts:**
- ESP32 development board (2.4 GHz WiFi)
- dual H-bridge DC motor driver module
- 2 × DC motors, one for each curtain
- breadboard power supply module, powered by a 9 V battery for the motors
- LDR photoresistor with a resistor as a voltage divider
- breadboard and jumper wires

## Project structure

```
web/                          dashboard (open index.html in a browser)
hardware/smart_curtains/      ESP32 firmware (Arduino)
media/                        photos and videos of the build
```

## Run it

**Dashboard:** open `web/index.html` in a browser, or host the `web/` folder on GitHub Pages.

**Firmware:**
1. Install the **ESP32 board package** and the **Firebase Arduino Client Library for ESP8266 and ESP32** (by Mobizt) in the Arduino IDE.
2. Copy `hardware/smart_curtains/secrets.example.h` to `secrets.h` and fill in your WiFi and Firebase details. `secrets.h` is ignored by git.
3. In Firebase, enable **Anonymous** sign-in (Authentication) and create a **Realtime Database**.
4. Upload `smart_curtains.ino` to the ESP32 and open the Serial Monitor at 115200 baud.

## Tech

ESP32 · Arduino C++ · Firebase Realtime Database · Firebase Auth (anonymous) · NTP · HTML · CSS · JavaScript (ES modules)
