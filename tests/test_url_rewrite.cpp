// Host test for the URL rewrite: g++ -std=c++17 -I esphome/cardputer/components/media_url_rewrite
#include <cassert>
#include <cstdio>
#include "url_rewrite.h"

using url_rewrite::rewrite_url;

int main() {
  // HA proxy URL via HA's local URL (no port) -> http, port 8123
  assert(rewrite_url("https://ha.example.com/api/esphome/ffmpeg_proxy/abc/def.mp3?x=1", "192.0.2.5", 8123) ==
         "http://192.0.2.5:8123/api/esphome/ffmpeg_proxy/abc/def.mp3?x=1");
  // Music Assistant stream server with its own port and an IP from another network -> port kept
  assert(rewrite_url("http://198.51.100.10:8097/flow/abc/player.mp3", "192.0.2.5", 8123) ==
         "http://192.0.2.5:8097/flow/abc/player.mp3");
  assert(rewrite_url("http://ha.local:8123/api/tts_proxy/t.wav", "192.0.2.5", 8123) ==
         "http://192.0.2.5:8123/api/tts_proxy/t.wav");
  // IPv6 peer and IPv6 host
  assert(rewrite_url("http://[fd00::1]:8097/x", "fd00::5", 8123) == "http://[fd00::5]:8097/x");
  assert(rewrite_url("http://[fd00::1]/x", "::ffff:192.0.2.5", 8123) == "http://192.0.2.5:8123/x");
  // credentials in the URL are dropped; no path stays empty
  assert(rewrite_url("http://user:pw@host:9000/s", "192.0.2.5", 8123) == "http://192.0.2.5:9000/s");
  assert(rewrite_url("https://ha.example", "192.0.2.5", 8123) == "http://192.0.2.5:8123");
  // no HA connection or no scheme: unchanged
  assert(rewrite_url("https://ha.example/api/x", "", 8123) == "https://ha.example/api/x");
  assert(rewrite_url("not-a-url", "192.0.2.5", 8123) == "not-a-url");
  std::puts("url_rewrite: all tests passed");
}
