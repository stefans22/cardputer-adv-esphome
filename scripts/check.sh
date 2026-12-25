#!/usr/bin/env bash
# Runs all local checks without flashing. Inside `nix develop`: ./scripts/check.sh [--compile]
set -euo pipefail
cd "$(dirname "$0")/.."
if [ ! -f esphome/secrets.yaml ]; then
  # test version with a random API key, only for local checks
  key=$(head -c32 /dev/urandom | base64)
  sed "s|AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA=|$key|" esphome/secrets.yaml.example > esphome/secrets.yaml
fi
tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT
g++ -std=c++17 -Wall -Wextra -Werror -I esphome/cardputer/include tests/test_ui_state.cpp -o "$tmp/t" && "$tmp/t"
g++ -std=c++17 -Wall -Wextra -Werror -I esphome/cardputer/include tests/test_hid_keys.cpp -o "$tmp/h" && "$tmp/h"
g++ -std=c++17 -Wall -Wextra -Werror -I esphome/cardputer/components/media_url_rewrite tests/test_url_rewrite.cpp -o "$tmp/u" && "$tmp/u"
PYTHONDONTWRITEBYTECODE=1 ha-python tests/test_ha_integration.py
yamllint -s -d '{extends: relaxed, rules: {line-length: {max: 160}}}' esphome/cardputer-remote.yaml esphome/cardputer
# Same file as users have, but with the firmware from this working tree instead of GitHub
sed 's|^  remote: github://.*|  remote: !include cardputer/remote.yaml|' esphome/cardputer-remote.yaml > esphome/local.yaml
grep -q '^  remote: !include' esphome/local.yaml
esphome config esphome/local.yaml > "$tmp/config.log" || { cat "$tmp/config.log"; exit 1; }
echo "esphome config: ok"
if [ "${1:-}" = "--compile" ]; then esphome compile esphome/local.yaml; fi
