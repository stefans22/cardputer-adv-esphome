# 0012 Home Assistant integration via HACS

Status: accepted, labels changed by [0017](0017-search-in-home-assistant.md)
Date: 2026-12-25

HACS is built into Home Assistant as the Marketplace since 2026.11; everything below applies to both.

## Context
The Home Assistant side was a YAML package plus a Jinja file (ADR 0006): copied by hand, enabled in
`configuration.yaml`, tied to the device name, with labels compiled into the firmware. The device also needed permission
to perform Home Assistant actions.

## Decision
- **Integration:** `custom_components/cardputer_remote/` in this repository replaces the package. HACS installs it from
  the GitHub releases, so firmware and integration share version numbers. The device and both labels are chosen in the
  setup dialog; one entry per device.
- **HA → device:** still ESPHome API actions (`set_favorites`, `set_players`, `set_entities`, `set_detail`,
  `set_now_playing`), plus `set_answer` for typed questions and `hello`, which asks a connected device to say hello.
- **Device → HA:** only events: `esphome.cardputer_hello` (protocol, language, active player and entity), `_active`,
  `_command` and `_question`. ESPHome passes events on without the permission for actions. In exchange the integration
  only accepts commands for entities with one of the two labels and for Music Assistant players.
- **Compatibility:** the hello event carries a protocol number. If it differs from the integration's, Home Assistant
  shows a repair hint and the integration sends nothing. It is raised only for incompatible changes, so most updates
  can be installed on one side first. 1.x firmware sends no number and counts as 1.
- **Old package:** if `script.cardputer_command` still exists, a repair hint asks to remove the package.

## Consequences
Updates and rollbacks are a click in HACS plus a restart. Labels change without a new flash, and the device can be
renamed. The logic is Python and has to follow Home Assistant's API changes; `tests/test_ha_integration.py` runs it in
a real Home Assistant core. The sensors "Settings", "Active player" and "Active entity" are gone. Groups with a label
appear as one entity, no longer as their members.
