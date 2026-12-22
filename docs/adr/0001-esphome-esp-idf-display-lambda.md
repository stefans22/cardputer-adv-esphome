# 0001 ESPHome with esp-idf and a display lambda

Status: accepted
Date: 2026-12-21

## Context
The device should integrate seamlessly with Home Assistant and run without PSRAM. LVGL needs a lot of RAM for
buffers and widgets.

## Decision
Firmware with ESPHome on the `esp-idf` framework. The display is drawn by a `display` lambda that calls C++ drawing
code (`include/ui_draw.h`), no LVGL. Redraws happen only on changes (`update_interval: never`).

## Consequences
Less RAM and full control over the layout, at the cost of hand-written drawing code. Few fonts, glyphs limited to
ASCII, German umlauts, ß and a few symbols.
