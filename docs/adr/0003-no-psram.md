# 0003 Firmware without PSRAM

Status: accepted
Date: 2026-12-21

## Context
The Cardputer-Adv uses an ESP32-S3FN8. In Espressif's naming, "N8" without "R" means 8 MB flash and no PSRAM.
M5Stack's datasheet lists no PSRAM.

## Decision
No `psram:` component. The firmware budgets about 300 KB of usable RAM. Free heap and the largest block are sent to
Home Assistant as sensors and recorded after each stage.

## Consequences
No images or album art, few fonts, small audio buffers, no large TCP windows, and no BLE proxy together with
podcast playback.
