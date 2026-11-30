# ESP32 Wearable Monitoring Prototype

An ESP32 wearable experiment that brings pulse sensing, motion, GPS, and ambient temperature into an OLED display and a Cloud Firestore dashboard feed.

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
