# AGENTS.md

Guidance for AI coding agents working on this repository. Details live in `docs/`; this file only lists what you
need before changing anything.

## What this is

ESPHome firmware that turns the **M5Stack Cardputer-Adv** (ESP32-S3FN8, **no PSRAM**) into a remote for Home
Assistant and Music Assistant, plus the Home Assistant integration (`custom_components/cardputer_remote/`). Start with
[docs/architecture.md](docs/architecture.md); decisions are in [docs/adr/](docs/adr/).

## Commands

```sh
nix develop                     # ESPHome, yamllint, g++, ha-python (Python with Home Assistant)
./scripts/check.sh              # host tests (C++, HA integration), yamllint, esphome config
./scripts/check.sh --compile    # also builds the firmware; run before every commit that touches esphome/
python3 tools/screenshots/render.py   # regenerate docs/images after UI changes (needs one --compile first)
```

Never flash from here. Users flash via OTA in the ESPHome Device Builder (ADR 0002).

## Rules

- **Hard requirement: the device must last.** Nothing may wear out hardware in normal use:
  - **Flash:** no periodic or per-boot flash writes. Deep sleep makes every wake-up a boot, so state that must survive
    goes to RTC memory (`include/rtc_store.h`, ESPHome `storage: rtc`), never to NVS/flash. Flash writes only for
    user-initiated settings changes (e.g. the maximum volume), and never in loops or on every state update.
  - **Speaker and amplifier:** keep the codec level capped ("Maximum volume" 65 %), avoid pops and level jumps (DAC
    muted while idle, ramp down before sleep), never start audio at the +32 dB boot default.
  - **Display, LEDs, microphone, battery:** backlight only as long as needed (timeout), no permanently lit LEDs, no
    gain settings that clip, deep sleep instead of idling. Review every change for its effect on wear and battery.

- **Only the Cardputer-Adv.** Pins, keyboard (TCA8418) and audio (ES8311) differ from the original Cardputer.
  Check the Adv schematic or M5Unified before assuming hardware behavior.
- **Framework esp-idf, drawing in C++** (`include/ui_draw.h`), no LVGL. Keep RAM low: no images, few fonts, small
  buffers, no `psram:`; check the free-heap sensor after changes that add buffers.
- **Logic stays testable:** `include/ui_state.h` must not include ESPHome headers. Extend `tests/test_ui_state.cpp`
  for new keys or state; extend `tests/test_ha_integration.py` when changing the integration.
- **Settings:** every option is a substitution with a default in `esphome/cardputer/remote.yaml`; users override it in
  `cardputer-remote.yaml`. New firmware parts are included from `cardputer/remote.yaml`, never from
  `cardputer-remote.yaml`, and C++ headers from `packages/ui.yaml`, because users load `cardputer/` from GitHub by
  version (ADR 0011). No `!secret` inside `cardputer/`; paths there are relative to the YAML file.
- **Languages:** on-device texts go through `ui::tr("English", "Deutsch")`; HA status texts through
  `WORDS` in `custom_components/cardputer_remote/entries.py`, dialogs through `translations/`. Repository content (code, comments, docs, commit messages) is English.
- **Firmware and integration** are released together. Raise the protocol number in `packages/ha_bridge.yaml` and
  `const.py` when an old version of one no longer works with a new version of the other (ADR 0012).
- **Audio:** microphone and speaker never run at the same time, the DAC is muted while idle, I²S runs at 32 bits
  (ADR 0009). Don't enable `full_duplex` or change the bit depth without a test on the device.
- **Public repository:** no secrets (only `secrets.yaml.example`), no personal names, hostnames, IP addresses or
  internal links; use example data (`ha.example.com`, `192.0.2.x`). Local refs under `refs/archive/` contain
  private history: never push them (no `git push --mirror`).
- **Commit messages** follow Conventional Commits (`feat:`, `fix:`, `docs:` ...); they decide the next version
  (semantic-release, see [docs/releasing.md](docs/releasing.md)). Mark changes that need users to edit their
  configuration as breaking (`feat!:`).
- Record significant decisions as a new ADR (`docs/adr/template.md`) and notable findings in
  `docs/development-log.md`. Keep `docs/setup.md` and `docs/usage.md` in sync with options and keys.
