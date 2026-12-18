# ESP32 Wearable Monitoring Prototype

An ESP32 wearable experiment that brings pulse sensing, motion, GPS, and ambient temperature into an OLED display and a Cloud Firestore dashboard feed.

**Full build guide:** wiring, parts list, firmware notes and bench photos are in the [complete ESP32 Wearable Monitoring Prototype guide on SMB Robotics](https://smbrobotic.com/robotics-build-guides/esp32-wearable-monitoring-prototype/).

**Stage** · Firmware prototype

## System overview

```mermaid
flowchart TD
    n0["Pulse, motion, GPS and temperature inputs"] --> n1["ESP32 acquisition and alert logic"]
    n1["ESP32 acquisition and alert logic"] --> n2["OLED and Firestore telemetry"]
    n2["OLED and Firestore telemetry"] --> n3["Optional GSM SMS request"]
```

## Project notes

- The firmware uses MPU6050 motion data in an experimental alert state machine.
- An attached GSM module is intended to send SMS when the alert state is reached.

## Components

| Component | Use | Verified model or detail |
| --- | --- | --- |
| ESP32 DevKit | Acquisition and display controller | PlatformIO esp32dev |
| Analog pulse sensor | Pulse input | Module model not specified |
| MPU6050 | Motion sensing | I2C address 0x68 |
| DHT11 | Ambient sensing | Named in firmware |
| SH1106G OLED | Local readout | 128 × 64, I2C address 0x3C |
| Serial GPS receiver | Original position input | UART2, module model not specified |
| Serial GSM modem | Original SMS transport | UART1, module model not specified |

## Pin assignments

| Board | Signal | Pin | Notes |
| --- | --- | --- | --- |
| ESP32 DevKit (esp32dev) | Pulse sensor signal | GPIO34 | ADC input |
| ESP32 DevKit (esp32dev) | DHT11 data | GPIO15 | Temperature input |
| ESP32 DevKit (esp32dev) | OLED and MPU6050 SDA | GPIO21 | I2C data |
| ESP32 DevKit (esp32dev) | OLED and MPU6050 SCL | GPIO22 | I2C clock |
| ESP32 DevKit (esp32dev) | GSM RX | GPIO27 | ESP32 UART1 receive |
| ESP32 DevKit (esp32dev) | GSM TX | GPIO26 | ESP32 UART1 transmit |
| ESP32 DevKit (esp32dev) | GPS RX | GPIO16 | ESP32 UART2 receive |
| ESP32 DevKit (esp32dev) | GPS TX | GPIO17 | ESP32 UART2 transmit |

## Setup and verification

1. Use synthetic or bench inputs to check that the OLED displays each channel independently.
2. Simulate an alert state and verify the local state transitions with notification delivery disabled.
3. For dashboard integration, use a sandbox project and dummy values without identity or location data.

## Configuration notes

- The firmware specifies OLED 0x3C and MPU6050 0x68 on I2C.
- Signal readings and alert logic are experimental and have no documented clinical or emergency-use validation.

## Release notes

- The public bench copy keeps the display and sensing logic. It removes the original Firestore integration and defaults to no SMS transmission. The device is a sensor experiment.

## Source files

- [source/platformio.ini](source/platformio.ini)
- [source/src/main.cpp](source/src/main.cpp)

## Built by SMB Robotics

This project was built and tested by [SMB Robotics](https://smbrobotic.com/), an engineering team in Pakistan. Browse more open builds in our [ESP32 project ideas we have actually built](https://smbrobotic.com/esp32-project-ideas/). Need a custom version? See our [custom robotics services](https://smbrobotic.com/custom-robotics-services/) and [custom PCB design services](https://smbrobotic.com/custom-pcb-design-services/).
