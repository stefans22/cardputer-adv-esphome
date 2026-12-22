# 0007 Rewrite stream URLs to the IP of the HA connection

Status: accepted
Date: 2026-12-21

## Context
Home Assistant and Music Assistant play on ESPHome media players through URLs on Home Assistant's configured local
address (or Music Assistant's stream server address). In setups with several networks this address may be
unreachable from the device's network, e.g. an HTTPS name resolving to another network, and it cannot always be
changed because other clients depend on it. The device itself is reachable from Home Assistant.

## Decision
The component `components/media_url_rewrite` puts a visible media player in front of the internal speaker media
player and forwards every command. With `enabled: true` (substitution `rewrite_stream_urls`) it replaces the host of
every URL with the IP Home Assistant's API connection comes from and uses plain HTTP; a port in the URL is kept
(Music Assistant, e.g. 8097), otherwise 8123 applies. A subclass is impossible because `SpeakerMediaPlayer` is
`final`. The URL logic sits in `url_rewrite.h` without ESPHome dependencies and is tested by
`tests/test_url_rewrite.cpp`. Spoken answers from push-to-talk stream over the API and need no URL.

## Consequences
Off by default. When on: no HTTPS on the device (saves RAM); the device must reach Home Assistant on TCP 8123 and
Music Assistant's stream port, no NAT may sit between the two, and Music Assistant must run on the same machine.
Direct external URLs stop working, but Home Assistant proxies all streams for ESPHome players anyway. The component
uses internal ESPHome APIs (`active_clients`, `get_peername_to`) and may need updates with new ESPHome versions.
