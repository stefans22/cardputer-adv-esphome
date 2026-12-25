# Setup

## 1. Development environment (local)

Requires Nix with flakes (`experimental-features = nix-command flakes` in `~/.config/nix/nix.conf`).

```sh
nix develop
./scripts/check.sh            # host tests (C++, HA templates), yamllint, esphome config
./scripts/check.sh --compile  # also esphome compile (the first run downloads the ESP-IDF toolchain)
```

Without `esphome/secrets.yaml`, `check.sh` creates a test version with a random key; it is only good for checks.
The firmware is never flashed locally (ADR 0002). The ESPHome version of the flake (`nixos-unstable`) should not be
newer than the one in your Device Builder. Update with `nix flake update`.

## 2. Device in the ESPHome Device Builder

Copy `esphome/cardputer-remote.yaml` to `/config/esphome/` and set the version after the `@` in its last line to the
[latest release](https://github.com/stefans22/cardputer-adv-esphome/releases). ESPHome loads everything else from
GitHub when building, so the Device Builder needs internet access.

The shared `/config/esphome/secrets.yaml` needs `wifi_ssid`, `wifi_password` and `cardputer_api_key`. Create the API
key with `openssl rand -base64 32`; OTA uses the same key.

Options in `cardputer-remote.yaml` under `substitutions`:

| Option | Meaning |
|---|---|
| `language` | `en` or `de`: texts on the device and status texts from Home Assistant |
| `favorites_label` | Home Assistant label for up to 9 favorites (default `cardputer_favorite`) |
| `search_label` | Home Assistant label for searchable entities (default `cardputer`) |
| `backlight_timeout_s` | seconds until the display turns off |
| `backlight_brightness` | maximum backlight in percent (default 70; lower lasts longer and saves battery) |
| `battery_empty_v` | below this battery voltage (default 3.3) the device shows "Battery empty" and sleeps |
| `sleep_timeout_min` | deep sleep after this many minutes without input (`"0"` = never) |
| `log_level` | `WARN` by default; `INFO` shows commands, `DEBUG` everything (for troubleshooting) |
| `rewrite_stream_urls` | `"true"` if the device cannot reach Home Assistant's local URL (ADR 0007) |

All settings live in this file. The device reports language and labels to Home Assistant through its "Settings"
sensor, so the Home Assistant side needs no configuration of its own.

**First flash over USB**, OTA from the Device Builder afterwards. A sleeping device cannot receive updates: turn on
the "Stay awake" switch on the device page first (or press a key right before installing).

**First flash:**

1. In the Device Builder: Install > Manual download (factory format).
2. Connect the Cardputer via USB-C, open <https://web.esphome.io> in Chrome or Edge and install the file.
3. If it does not connect: hold G0 and briefly press reset (download mode).

## 3. Home Assistant

1. **Add the device:** Settings > Devices & services > ESPHome, with the API key.
2. **Allow actions:** in the ESPHome integration, on the entry of the device: Configure (possibly under ⋮) >
   "Allow the device to perform Home Assistant actions". Without it no lists and no commands arrive
   (log: "client has not subscribed to actions").
3. **Package and templates:**
   - `homeassistant/packages/cardputer_remote.yaml` to `/config/packages/`
   - `homeassistant/custom_templates/cardputer.jinja` to `/config/custom_templates/`
   - in `configuration.yaml`, unless already there:
     ```yaml
     homeassistant:
       packages: !include_dir_named packages
     ```
   - restart Home Assistant (Developer tools > YAML > "Check configuration" helps first).
4. **Labels:** give the favorites label to up to 9 entities (sorted by name, keys `1`–`9`), and the search label to
   everything that should be searchable (favorites are included, at most 300).
5. **Device name:** the package expects the ESPHome name `cardputer-remote` (actions `esphome.cardputer_remote_*`,
   sensors `sensor.cardputer_remote_*`). After renaming the device, replace `cardputer_remote` in the package.
6. **Voice pipeline:** create a pipeline under Settings > Voice assistants (e.g. Whisper and Piper) and select it in
   the "Assistant" field on the device page. Typed questions go to Home Assistant's default agent.

## 4. Music Assistant and the media player

- In Music Assistant open Settings > Providers > "Home Assistant MediaPlayers" and select the device's player in the
  "Player" field. Without a selection Music Assistant imports no players.
- If the device cannot reach the URL Home Assistant hands out (separate networks, reverse proxy with HTTPS), set
  `rewrite_stream_urls: "true"`. The device must then reach Home Assistant on TCP 8123 and Music Assistant's stream
  port, and Music Assistant must run on the same machine as Home Assistant (ADR 0007).
- Volume: "Player" is the normal control; "Maximum volume" is the codec's base level (65 % works, higher clips).

## 5. Updating

- Firmware: change the version after the `@` in `cardputer-remote.yaml` and install via OTA. To go back, enter the
  old version. New options have defaults in the firmware, so nothing else in the file has to change.
- From 1.x: add the `wifi:` and `api:` blocks and the `remote:` line from the new `cardputer-remote.yaml` to yours and
  keep your `substitutions`. After a successful install you can delete `/config/esphome/cardputer/`.
- Home Assistant side, if changed: copy the package and `cardputer.jinja`, then reload automations, scripts and
  template entities, or restart. Custom templates need a restart or "Reload custom Jinja2 templates".
