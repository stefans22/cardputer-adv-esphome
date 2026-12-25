# Cardputer HA Remote

ESPHome firmware that turns the **M5Stack Cardputer-Adv** into a fast pocket remote for Home Assistant and
Music Assistant.

- **Favorites:** up to 9 entities chosen by a Home Assistant label; `1`–`9` toggles them, a control view sets
  brightness, temperature, volume or position
- **Search:** all entities with a second label, with autocompletion; opens the control view
- **Assist:** push-to-talk on G0 and a text input for the conversation agent, sharing one history
- **Text:** type into text fields on an Apple TV
- **Music:** control every Music Assistant player; the Cardputer itself is a player too (podcasts)
- **Infrared:** transmitter for Home Assistant's infrared integrations, e.g. to control a television
- **Bluetooth keyboard:** `Ctrl + B` turns it into a keyboard for tablets and phones (not yet tested on the device)
- Deep sleep after inactivity, woken by any key; emergency stop `Ctrl + Space`; display wakes on motion
- Status LED, battery level with charging indicator (no deep sleep while charging), English and German UI
- Runs without PSRAM

| Favorites | Search | Music |
|---|---|---|
| ![Favorites](docs/images/favorites.png) | ![Search](docs/images/search.png) | ![Music](docs/images/music.png) |

The screenshots are rendered on a PC with the firmware's own drawing code and fonts (example data,
`tools/screenshots/render.py`).

```sh
nix develop                     # ESPHome, yamllint, g++, ha-python (Python with Home Assistant)
./scripts/check.sh              # host tests, HA integration test, yamllint, esphome config
./scripts/check.sh --compile    # also build the firmware
```

Flashing and device management happen in the ESPHome Device Builder in Home Assistant; locally the firmware is only
built and checked.

**Installation:** the Home Assistant side is an integration for the
Home Assistant Marketplace (formerly HACS), the firmware is built by the
ESPHome Device Builder. See [Setup](docs/setup.md).

[![Open the repository in the Marketplace](https://my.home-assistant.io/badges/hacs_repository.svg)](https://my.home-assistant.io/redirect/hacs_repository/?owner=stefans22&repository=cardputer-adv-esphome&category=integration)

- [Setup](docs/setup.md): device and Home Assistant from scratch
- [Usage](docs/usage.md): all keys
- [Architecture](docs/architecture.md): files, data flow, audio, memory
- [Documentation and ADRs](docs/README.md)
- [Releasing](docs/releasing.md): versions and the release workflow

Only the **Cardputer-Adv** is supported; the original Cardputer has a different keyboard controller and audio chip.

## License

MIT, see [LICENSE](LICENSE).

Third-party material is not part of this repository but used at build time or as a reference:

- [Roboto](https://fonts.google.com/specimen/Roboto) font (Apache 2.0) and
  [Material Design Icons](https://pictogrammers.com/library/mdi/) (Apache 2.0), downloaded by ESPHome when building.
- The keyboard layout table follows the [cardputer-adv-keyboard](https://crates.io/crates/cardputer-adv-keyboard)
  crate (MIT or Apache 2.0); audio pins and codec settings follow
  [M5Unified](https://github.com/m5stack/M5Unified) (MIT).
