# 0002 Flash and manage in Home Assistant

Status: accepted, copying the folder superseded by [0011](0011-firmware-from-github.md)
Date: 2026-12-21

## Context
ESPHome devices are flashed and managed centrally in the ESPHome Device Builder in Home Assistant. Development and
checks happen in this repository with the Nix environment.

## Decision
Locally the firmware is only validated and built (`esphome config`, `esphome compile`), never flashed. The Device
Builder flashes via OTA; the very first flash goes over USB with web.esphome.io.

Everything device-specific lives under `esphome/`: one main file and the `cardputer/` folder, copied unchanged to
`/config/esphome/`. Secrets come only from the shared `/config/esphome/secrets.yaml`; keys are prefixed
`cardputer_` so they don't clash with other devices. C++ includes are declared inside `cardputer/`, so copying that
folder is enough for code changes.

## Consequences
The local ESPHome version and the Device Builder version should match. Paths in `includes:` are relative to the
configuration folder, so the folder structure in Home Assistant must match `esphome/`.
