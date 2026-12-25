#!/usr/bin/env bash
# Runs all local checks without flashing. Inside `nix develop`: ./scripts/check.sh [--compile]
set -euo pipefail
cd "$(dirname "$0")/.."
tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT
g++ -std=c++17 -Wall -Wextra -Werror -I esphome/cardputer/include tests/test_ui_state.cpp -o "$tmp/t" && "$tmp/t"
g++ -std=c++17 -Wall -Wextra -Werror -I esphome/cardputer/include tests/test_hid_keys.cpp -o "$tmp/h" && "$tmp/h"
g++ -std=c++17 -Wall -Wextra -Werror -I esphome/cardputer/components/media_url_rewrite tests/test_url_rewrite.cpp -o "$tmp/u" && "$tmp/u"
PYTHONDONTWRITEBYTECODE=1 ha-python tests/test_ha_integration.py
yamllint -s -d '{extends: relaxed, rules: {line-length: {max: 160}}}' esphome/cardputer-remote.yaml esphome/cardputer
./scripts/build.sh "$@"
