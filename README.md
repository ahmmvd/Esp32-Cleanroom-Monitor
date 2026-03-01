# Esp32-Cleanroom-Monitor
ESP32‑based clean‑room temperature and humidity monitor with OLED display, alarm logic and ThingSpeak cloud logging (20–25 °C, 45–60 % RH pharma range).

## Wiring overview

![ESP32 clean room monitor wiring](Wiring.png)

## Highlights

- ESP32 + DHT22 for temperature and %RH
- OLED “front panel” showing live values and alarm state
- Alarm logic for out‑of‑range conditions (TEMP LOW/HIGH, HUM LOW/HIGH)
- Periodic upload of readings and alarm code to a ThingSpeak channel
- Simple task‑based firmware (sensor / display / cloud upload)

## Hardware

- ESP32 DevKit
- DHT22 sensor (DATA on GPIO 15)
- 0.96" SSD1306 I2C OLED (SDA 21, SCL 22)
- LED + resistor on GPIO 2, buzzer on GPIO 5


