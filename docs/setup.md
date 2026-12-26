# Setup

## 1. Development environment (local)

Requires Nix with flakes (`experimental-features = nix-command flakes` in `~/.config/nix/nix.conf`).

```sh
nix develop
./scripts/check.sh            # host tests (C++, HA integration), yamllint, esphome config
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
| `backlight_timeout_s` | seconds until the display turns off |
| `backlight_brightness` | maximum backlight in percent (default 70; lower lasts longer and saves battery) |
| `battery_empty_v` | below this battery voltage (default 3.3) the device shows "Battery empty" and sleeps |
| `sleep_timeout_min` | deep sleep after this many minutes without input (`"0"` = never) |
| `log_level` | `WARN` by default; `INFO` shows commands, `DEBUG` everything (for troubleshooting) |
| `rewrite_stream_urls` | `"true"` if the device cannot reach Home Assistant's local URL (ADR 0007) |

Favorites and searchable entities are chosen in Home Assistant (step 3).

**First flash over USB**, OTA from the Device Builder afterwards. A sleeping device cannot receive updates: turn on
the "Stay awake" switch on the device page first (or press a key right before installing).

**First flash:**

1. In the Device Builder: Install > Manual download (factory format).
2. Connect the Cardputer via USB-C, open <https://web.esphome.io> in Chrome or Edge and install the file.
3. If it does not connect: hold G0 and briefly press reset (download mode).

## 3. Home Assistant

1. **Add the device:** Settings > Devices & services > ESPHome, with the API key.
2. **Integration:** install it from the Marketplace (Home Assistant 2026.11 or newer; before that, the same works with
   [HACS](https://hacs.xyz) from 2026.8):
   - Settings > Marketplace > Add from link, enter `stefans22/cardputer-adv-esphome` and install it. The Marketplace asks
     for a connection to GitHub.
   - Other releases: ⋮ > Install another version on the page of the repository.
3. **Set it up:** Settings > Devices & services > Add integration > "Cardputer Remote". Choose the Cardputer
   and up to 5 favorites; their order is the order of the keys `1`–`5`. "Reconfigure" on the integration changes
   everything later. Its entry is called "Cardputer: Favorites & search"; the connection, the voice pipeline and updates
   of the device belong to the entry of ESPHome.
4. **Search** (optional): without further settings the search finds all entities except hidden, diagnostic and configuration
   ones. "Search: only these" and "Search: not these" in the same dialog narrow it down by type (light, switch ...) and by
   entity, device, area or label. An entity needs to match only one of the entries, and "not these" takes precedence. **The
   device can control everything it finds**, also locks and garage doors, plus the favorites and all Music Assistant players.
5. **Apple TV remote and typing** (optional): set up Home Assistant's Apple TV integration. All Apple TVs
   are available; exclude one as a device under "Search: not these" if its text fields should not open on the Cardputer.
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
- Integration: new releases appear under Settings > Updates, for repositories added from a link after up to 48 hours;
  restart Home Assistant afterwards. If firmware and integration do not fit together, Home Assistant shows a hint under
  Settings > Repairs.
- Prereleases: Settings > Devices & services > Marketplace > Cardputer Remote, enable the entity "Pre-release" and turn
  it on. Use the same version for the firmware, e.g. `@v2.2.0-beta.1`.

### From 2.x

Update integration and firmware together; until both are new, Home Assistant shows a hint and the lists stay as they are.

- The first 5 favorites by name are taken over. Change them and their order with "Reconfigure" on the integration.
- The search finds everything now, no longer only entities with the search label. To keep the old selection, choose that label
  under "Search: only these". Otherwise the labels are no longer needed.

To go back, install the old version of both; the labels chosen before still apply.

### From 1.x

1. In `/config/esphome/cardputer-remote.yaml` add the `wifi:` and `api:` blocks and the `remote:` line from the new
   file and keep your `substitutions`, without `favorites_label` and `search_label`.
2. Delete `/config/packages/cardputer_remote.yaml` and `/config/custom_templates/cardputer.jinja`. Lists and commands
   stop working until step 4.
3. Install the integration from the Marketplace, restart Home Assistant and set it up.
4. Turn on "Stay awake" and install the firmware via OTA. Afterwards you can delete `/config/esphome/cardputer/` and
   turn off "Allow the device to perform Home Assistant actions" in the ESPHome integration.

## 6. Infrared (television)

The Cardputer appears in Home Assistant as an infrared transmitter ("Infrared" on the device page).

1. Settings > Devices & services > Add integration: choose the one for the brand, e.g. "LG Infrared", "Samsung
   Infrared", "Sony Infrared" or "Philips Infrared", and select the Cardputer as the infrared emitter.
2. Choose the new entities as favorites or search for them: the media player for volume and, if the integration has it, the
   "Power" button to turn the television on and off. Other buttons (HDMI 1, Home ...) work the same way.

Keys: see [Usage](usage.md#infrared). There is no receiver, so codes of other remotes cannot be learned.
