# Documentation

- [Setup](setup.md): development environment, device, Home Assistant, Music Assistant, updating
- [Usage](usage.md): tabs and all keys
- [Architecture](architecture.md): files, data flow between device and Home Assistant, audio, memory
- [Media player](media-player.md): podcasts on the device, memory limits, network notes
- [Releasing](releasing.md): versions, commit messages, the release workflow
- [Development log](development-log.md): what came up while building and testing each stage, and how it was solved

## Status

| Stage | Content | Status |
|---|---|---|
| 1 | Base: board, display, keyboard | done |
| 2 | Favorites dashboard and music control | done |
| 3 | Push-to-talk | done |
| – | Media player for podcasts | done, headphones untested |
| 4 | Typed questions for the conversation agent | done (Assist tab) |
| 5 | Entity search with autocompletion | done |
| – | Search in Home Assistant, favorites as icons (ADR 0017) | untested on the device |
| – | Deep sleep with wake-up on keys | done, sleep current not measured |
| – | Infrared transmitter for televisions | done |
| – | Bluetooth keyboard for tablets and phones | done |
| – | Keyboard layers, control view for colors and players, Apple TV remote | done |

## Architecture decision records

- [0001 ESPHome with esp-idf and a display lambda](adr/0001-esphome-esp-idf-display-lambda.md)
- [0002 Flash and manage in Home Assistant](adr/0002-flash-in-home-assistant.md)
- [0003 Firmware without PSRAM](adr/0003-no-psram.md)
- [0004 Decode the keyboard in C++](adr/0004-keyboard-in-cpp.md)
- [0005 Nix flake as development environment](adr/0005-nix-flake.md)
- [0006 Interface between device and Home Assistant](adr/0006-ha-interface.md)
- [0007 Rewrite stream URLs to the IP of the HA connection](adr/0007-rewrite-stream-urls.md)
- [0008 Controls with four tabs](adr/0008-controls.md)
- [0009 Audio path without MCLK and without full duplex](adr/0009-audio-path.md)
- [0010 Deep sleep with wake-up on keys](adr/0010-deep-sleep.md)
- [0011 Load the firmware from GitHub](adr/0011-firmware-from-github.md)
- [0012 Home Assistant integration via HACS](adr/0012-home-assistant-integration.md)
- [0013 Infrared through Home Assistant](adr/0013-infrared-through-home-assistant.md)
- [0014 Text fields on TVs](adr/0014-text-fields-on-tvs.md)
- [0015 Bluetooth keyboard with NimBLE, loaded on demand](adr/0015-bluetooth-keyboard.md)
- [0016 Keyboard layers, and only Space switches](adr/0016-keyboard-layers.md)
- [0017 Home Assistant searches, favorites are chosen in the integration](adr/0017-search-in-home-assistant.md)

New ADRs: next number, template [adr/template.md](adr/template.md).
