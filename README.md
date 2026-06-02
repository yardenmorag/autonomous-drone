# Autonomous Quadcopter Drone & Custom RC Controller

A fully homemade 5" quadcopter drone with a custom-built wireless RC controller, designed and built from scratch. The project covers mechanical design, PCB design, embedded firmware, and autonomous flight configuration.

---

## Overview

This project consists of two main components:

- **The Drone** — a 5" quadcopter with a 3D-printed frame, brushless motors, and an F405 flight controller running iNav firmware with GPS-based autonomous flight capabilities
- **The Controller** — a handheld RC controller built around an ESP32 microcontroller with dual joysticks, custom PCB, and 3D-printed enclosure

Communication between the controller and drone is handled by two ESP32s using the ESP-NOW protocol, with iBUS conversion on the drone side to interface with the flight controller.

---

## Features

- Fully custom wireless RC controller (no off-the-shelf transmitter)
- ESP-NOW communication at 50Hz with automatic failsafe
- Auto-calibrating joysticks on startup
- Incremental throttle control (stick center = hold altitude)
- Arm/disarm via joystick button with safety checks
- Emergency disarm via second joystick button
- iNav autonomous flight modes:
  - Position hold
  - Return to home
  - Waypoint navigation
- Custom PCB designed in EasyEDA, manufactured by JLCPCB
- 3D-printed frame and controller enclosure modeled in SolidWorks
- GPS module (BN-220, ublox M8) for autonomous navigation

---

## Hardware

### Drone

| Component | Details |
|---|---|
| Frame | Custom 3D-printed, PETG-CF, 5" |
| Motors | RS2205 2300KV (2CW + 2CCW) |
| ESC | 4-in-1 60A BLHeli_S, DSHOT300/600 |
| Flight Controller | F405 V2, iNav firmware |
| GPS | BN-220 (ublox M8, GLONASS) |
| Battery | 4S 1800mAh 45C LiPo, XT60 |
| Propellers | HQ5045 5" 3-blade |
| ESP32 (drone) | Handles ESP-NOW reception and iBUS output |

### Controller

| Component | Details |
|---|---|
| ESP32 (controller) | Main microcontroller |
| Joysticks | 2× KY023 dual-axis modules |
| PCB | Custom, designed in EasyEDA, manufactured by JLCPCB |
| Enclosure | Custom 3D-printed, designed in SolidWorks |
| Power | MB102 breadboard power supply, 9V battery |

---

## System Architecture

```
[Left Joystick]  ──┐
[Right Joystick] ──┤
[Arm Button]     ──┤── Controller ESP32 ══ ESP-NOW ══► Drone ESP32 ──► FC (iBUS) ──► ESCs ──► Motors
[Disarm Button]  ──┘                                       │
                                                           └──► GPS (iNav autonomous modes)
```

### Communication Flow

1. Controller ESP32 reads joystick analog values and button states
2. Values are auto-calibrated on startup and mapped to 1000–2000 RC range
3. A 20-byte packet is sent via ESP-NOW at 50Hz on WiFi channel 1
4. Drone ESP32 receives the packet and converts it to iBUS protocol
5. iBUS signal is sent to the flight controller via UART at 115200 baud
6. iNav processes the RC input and drives the ESCs via DSHOT300

---

## Firmware

### Controller ESP32

- Auto-calibrates joystick center values on boot
- Maps 4 axes (throttle, yaw, pitch, roll) to 1000–2000 range
- Incremental throttle: stick center holds current throttle
- Left joystick button: arm/disarm toggle with throttle-centered safety check
- Right joystick button: emergency disarm
- Failsafe: drone enters safe state if no packet received for 5 seconds

### Drone ESP32

- Receives ESP-NOW packets on WiFi channel 1
- Validates packet size before processing
- Converts RC values to iBUS frame and outputs via Serial1
- Triggers failsafe (throttle minimum, disarmed) on signal loss

---

## Software & Tools

| Tool | Purpose |
|---|---|
| Arduino IDE | ESP32 firmware development |
| SolidWorks | Frame and enclosure 3D modeling |
| EasyEDA | PCB schematic and layout |
| JLCPCB | PCB manufacturing |
| iNav Configurator | Flight controller setup and tuning |
| Bambu Lab A1 | 3D printing (PETG-CF frame, PLA enclosure) |

---

## iNav Configuration

| Setting | Value |
|---|---|
| Firmware | iNav 9.x |
| Board | FURYF4OSD |
| Receiver | iBUS via UART6 |
| GPS | ublox, UART3, 9600 baud |
| ESC Protocol | DSHOT300 |
| Autonomous modes | Position Hold, Return to Home, Waypoint |

---

## Pin Reference

### Controller ESP32

| Pin | Function |
|---|---|
| GPIO34 | Left joystick X (Yaw) |
| GPIO35 | Left joystick Y (Throttle) |
| GPIO32 | Right joystick X (Roll) |
| GPIO33 | Right joystick Y (Pitch) |
| GPIO26 | Left joystick SW (Arm/Disarm) |
| GPIO27 | Right joystick SW (Emergency Disarm) |

### Drone ESP32

| Pin | Function |
|---|---|
| GPIO13 | iBUS output → FC RX6 |
| VIN | Power from FC 5V BEC |
| GND | Common ground |

---

## Project Structure

```
/
├── firmware/
│   ├── controller_esp32.ino
│   └── drone_esp32.ino
├── pcb/
│   ├── schematic.json
│   └── gerber/
├── cad/
│   ├── frame/
│   └── controller_enclosure/
└── README.md
```

---

## Build Notes

- Joystick VCC must be powered from ESP32 3.3V pin (not 5V) to avoid ADC crosstalk
- Both ESP32s must be on the same WiFi channel (channel 1) for ESP-NOW to work reliably
- PETG-CF filament requires a hardened steel nozzle — brass nozzles will wear quickly
- Motor spin direction is set by wire swap (any 2 of 3 motor wires) not software
- Use Loctite threadlocker on all motor screws to prevent vibration loosening
- Always remove propellers before connecting battery for ground testing

---

Author

Yarden Morag

Mechanical Engineering Student
Interested in robotics, mechatronics, and biomimetic mechanical design.

License

This project is currently intended for educational and personal development purposes.

A formal open-source license can be added in the future.
