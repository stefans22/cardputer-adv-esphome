# 0004 Decode the keyboard in C++

Status: accepted
Date: 2026-12-21

## Context
The Adv's 56 keys sit on a TCA8418, wired as 7 rows × 8 columns. ESPHome's `keys:` option maps each position to
exactly one ASCII character. Shift and Fn layers, modifiers and special keys don't fit, and the letters a–r clash
with the numbers of single inputs.

## Decision
`tca8418` reports the raw key number (row × 10 + column + 1) via `on_key`. `include/ui_state.h` translates it with
two tables (normal, shift) and the Fn layer into characters or special keys. The layout comes from the
`cardputer-adv-keyboard` driver (0.2.6). Modifiers are binary sensors (pressed/released). `ui_state.h` has no ESPHome
dependency and is tested on the host with `tests/test_ui_state.cpp`.

## Consequences
Layout and state machine are testable without the device.
