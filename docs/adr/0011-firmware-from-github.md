# 0011 Load the firmware from GitHub

Status: accepted
Date: 2026-12-25

## Context
Every firmware update meant copying the `cardputer/` folder to `/config/esphome` (ADR 0002). ESPHome can load packages
from a Git repository, but its documentation rules out `!secret` in them, and paths relative to the configuration
folder do not exist there.

## Decision
Users keep one file, `cardputer-remote.yaml`, with their options, the `!secret` references and one line that loads
`cardputer/remote.yaml` from GitHub at a release tag. Headers and components are referenced as
`../../cardputer/...`: ESPHome tries the configuration folder first and then the folder of the YAML file that names
the path. The detour through `cardputer/` keeps the first lookup from hitting unrelated folders such as
`/config/components`.

## Consequences
An update is a changed version number, a rollback too. Building needs internet access and an ESPHome version that
resolves paths next to the declaring file (2026.9 or newer). Existing users change their `cardputer-remote.yaml` once,
hence a major version. `scripts/check.sh` replaces the GitHub line with the working tree.
