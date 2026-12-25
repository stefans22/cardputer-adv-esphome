"""Constants of the Cardputer Remote integration."""

DOMAIN = "cardputer_remote"

CONF_FAVORITES_LABEL = "favorites_label"
CONF_SEARCH_LABEL = "search_label"

# Version of the interface to the firmware (docs/adr/0012). Must match "protocol" in packages/ha_bridge.yaml; raise
# both when old firmware and new integration (or the other way round) no longer understand each other.
PROTOCOL = 2
