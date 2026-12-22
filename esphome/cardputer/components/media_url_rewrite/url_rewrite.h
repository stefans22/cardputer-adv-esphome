// Pure URL logic without ESPHome dependencies (host test: tests/test_url_rewrite.cpp).
#pragma once
#include <cstdint>
#include <string>

namespace url_rewrite {

// Replaces the host of a URL with peer (the IP Home Assistant connects from) and always uses http.
// A port in the URL is kept (e.g. 8097 for Music Assistant's stream server); without one, default_port applies
// (8123 for Home Assistant). The device then only talks to the machine running Home Assistant.
inline std::string rewrite_url(const std::string &url, std::string peer, uint16_t default_port) {
  if (peer.empty()) return url;
  if (peer.rfind("::ffff:", 0) == 0) peer = peer.substr(7);            // IPv4 in IPv6 notation
  else if (peer.find(':') != std::string::npos) peer = "[" + peer + "]";  // real IPv6 address
  size_t scheme = url.find("://");
  if (scheme == std::string::npos) return url;
  size_t host = scheme + 3;
  size_t path = url.find('/', host);
  if (path == std::string::npos) path = url.size();
  std::string authority = url.substr(host, path - host);
  size_t at = authority.rfind('@');
  if (at != std::string::npos) authority = authority.substr(at + 1);     // drop credentials
  std::string port = std::to_string(default_port);
  size_t colon = authority.rfind(':');
  if (colon != std::string::npos && authority.find(']', colon) == std::string::npos) port = authority.substr(colon + 1);
  return "http://" + peer + ":" + port + url.substr(path);
}

}  // namespace url_rewrite
