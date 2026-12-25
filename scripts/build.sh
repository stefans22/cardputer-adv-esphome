#!/usr/bin/env bash
# Checks the ESPHome configuration of this working tree with the installed ESPHome: ./scripts/build.sh [--compile]
set -euo pipefail
cd "$(dirname "$0")/.."
if [ ! -f esphome/secrets.yaml ]; then
  # test version with a random API key, only for local checks
  key=$(head -c32 /dev/urandom | base64)
  sed "s|AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA=|$key|" esphome/secrets.yaml.example > esphome/secrets.yaml
fi
log=$(mktemp); trap 'rm -f "$log"' EXIT
# Same file as users have, but with the firmware from this working tree instead of GitHub
sed 's|^  remote: github://.*|  remote: !include cardputer/remote.yaml|' esphome/cardputer-remote.yaml > esphome/local.yaml
grep -q '^  remote: !include' esphome/local.yaml
esphome config esphome/local.yaml > "$log" || { cat "$log"; exit 1; }
echo "esphome config: ok"
if [ "${1:-}" = "--compile" ]; then esphome compile esphome/local.yaml; fi
