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
g++ -std=c++17 -Wall -Wextra -Werror -I esphome/cardputer/components/media_url_rewrite tests/test_url_rewrite.cpp -o "$tmp/u" && "$tmp/u"
python3 tests/test_ha_templates.py
yamllint -s -d '{extends: relaxed, rules: {line-length: {max: 160}}}' esphome/*.yaml esphome/cardputer homeassistant
esphome config esphome/cardputer-remote.yaml > "$tmp/config.log" || { cat "$tmp/config.log"; exit 1; }
echo "esphome config: ok"
if [ "${1:-}" = "--compile" ]; then esphome compile esphome/cardputer-remote.yaml; fi
