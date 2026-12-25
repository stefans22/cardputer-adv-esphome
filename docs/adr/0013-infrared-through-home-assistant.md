# 0013 Infrared through Home Assistant

Status: accepted
Date: 2026-12-25

## Context
The Cardputer-Adv has an infrared LED on GPIO44 (M5Stack's pin map and schematic; to ground through 22 Ω, so active
high) and no receiver. It should control televisions and similar devices. The codes could live in the firmware, which
works without Wi-Fi, or in Home Assistant, which has infrared entities since 2026.4 and integrations for several brands.

## Decision
- The firmware is only a transmitter: `remote_transmitter` plus `ir_rf_proxy`, seen in Home Assistant as an infrared
  entity. Brand integrations (LG, Samsung, Sony, Philips ...) use it and bring the codes.
- Their media players and buttons are controlled like every other entity, with the favorites or search label.
- Infrared is one-way. For media players without a known volume the integration sends volume up/down instead of a
  value, and the device shows the state instead of a percentage. If their state is only assumed, "toggle" means power.
- The status LED uses one RMT block instead of all four, so the infrared transmitter gets one.

## Consequences
No codes in the firmware and hardly any RAM. A key press travels to Home Assistant and back before the LED sends, so it
needs the network. Home Assistant can only send while the Cardputer is awake and points at the device. Codes of other
remotes cannot be learned. ESPHome marks its infrared component as experimental.
