# 0005 Nix flake as development environment

Status: accepted
Date: 2026-12-21

## Context
Build and test tools should be reproducible and available without global installs.

## Decision
`flake.nix` provides a dev shell with `esphome`, `yamllint`, `gcc` and Python with `jinja2` and `pyyaml`, from
`nixos-unstable`. `flake.lock` is committed. `scripts/check.sh` runs all checks.

## Consequences
ESPHome (PlatformIO/ESP-IDF) downloads its toolchain to the user's cache on the first compile; it is not part of the
flake. This works on Debian and macOS; NixOS may additionally need `nix-ld`.
