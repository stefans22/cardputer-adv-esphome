# 0006 Interface between device and Home Assistant

Status: superseded by [0012](0012-home-assistant-integration.md)
Date: 2026-12-21

## Context
Favorites, players and searchable entities should change in Home Assistant without reflashing. ESPHome fixes
`homeassistant` sensors at compile time. Logic that changes often should live in Home Assistant.

## Decision
- **HA → device:** API actions. `set_favorites` sends the whole favorites list with states
  ("entity_id;name;icon;state;text;value") on every change; with at most 9 entries that is small and the device
  needs no merging. `set_players` sends all Music Assistant players, `set_now_playing` the active player,
  `set_entities` the searchable entities without states (the search runs on the device), `set_detail` the state of
  the entity opened from the search.
- **Device → HA:** every key becomes a command (`toggle`, `step ±1` coarse, `nudge ±1` fine, `set 0..1`,
  `play_pause`, `next`, `previous`) for `script.cardputer_command`. The meaning per domain (step sizes, lock/unlock)
  lives in the script.
- **Selection as sensors:** the device reports the shown player and the entity opened from the search as text
  sensors ("Active player", "Active entity") instead of events. HA knows them after a restart, and template sensors
  watch exactly those entities.
- **Start:** on connect the device fires `esphome.cardputer_hello`; HA answers with all lists. Afterwards template
  sensors act as change detectors.
- **Typed questions:** `homeassistant.action` calls `conversation.process` with `capture_response`; the answer is
  at `response.response.speech.plain.speech` (HA wraps action responses in a `response` field).
- **Settings:** all options live in `cardputer-remote.yaml`. The device reports language and label names as the text
  sensor "Settings" ("language;favorites_label;search_label"), which the package reads. Formatting lives in the
  `cardputer.jinja` macro, because Home Assistant shares macros only through custom templates.
- **Fallback:** `packages/favorites.yaml` holds a fixed list that applies only until HA sends one.

## Consequences
The device needs permission to perform Home Assistant actions. The HA side depends on the action and sensor names
`esphome.cardputer_remote_*` and `sensor.cardputer_remote_*`; renaming the device requires replacing
`cardputer_remote` in the package. Changing a label requires a new flash.
