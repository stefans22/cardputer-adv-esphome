"""Constants of the Cardputer Remote integration."""

DOMAIN = "cardputer_remote"

CONF_FAVORITES = "favorites"  # entity IDs in the order of the keys 1 to 5
CONF_INCLUDE = "include"  # searchable entities; empty = all
CONF_EXCLUDE = "exclude"  # wins over include
CONF_DOMAINS = "domains"
CONF_TARGET = "target"

# Version of the interface to the firmware (docs/adr/0012). Must match "protocol" in packages/ha_bridge.yaml; raise
# both when old firmware and new integration (or the other way round) no longer understand each other.
PROTOCOL = 3

# Title of the entry, so that it is not called the same as the ESPHome entry of the device
TITLES = {"en": "Cardputer: Favorites & search", "de": "Cardputer: Favoriten & Suche"}

MAX_FAVORITES = 5  # as in the firmware (include/ui_state.h)
