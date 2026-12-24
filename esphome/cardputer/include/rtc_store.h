// Keeps a snapshot of the lists across deep sleep in RTC memory, which needs no flash writes (no wear).
// RTC memory survives deep sleep and resets but not power loss; a checksum detects power-on garbage.
#pragma once
#include <cstdint>
#include <cstring>
#include <string>
#if __has_include(<esp_attr.h>)
#include <esp_attr.h>
#endif
#ifndef RTC_NOINIT_ATTR
#define RTC_NOINIT_ATTR  // host tests: plain RAM
#endif

namespace rtc_store {

// shortcut: 6 KB holds favorites, players and a few dozen searchable entities; a longer search list is not kept
// and comes from Home Assistant after waking. Raise only if RTC memory allows (8 KB RTC slow memory, shared).
static constexpr size_t CAPACITY = 6144;
static constexpr uint32_t MAGIC = 0xCA7D5EED;

struct Block {
  uint32_t magic, length, checksum;
  char data[CAPACITY];
};
static RTC_NOINIT_ATTR Block block;  // header is included once (main.cpp)

inline uint32_t checksum(const char *d, size_t n) {
  uint32_t h = 2166136261u;  // FNV-1a
  for (size_t i = 0; i < n; i++) h = (h ^ uint8_t(d[i])) * 16777619u;
  return h;
}

inline bool fits(const std::string &s) { return s.size() <= CAPACITY; }

inline bool save(const std::string &s) {
  if (!fits(s)) return false;
  memcpy(block.data, s.data(), s.size());
  block.length = s.size();
  block.checksum = checksum(block.data, s.size());
  block.magic = MAGIC;
  return true;
}

inline bool load(std::string &out) {
  if (block.magic != MAGIC || block.length > CAPACITY || checksum(block.data, block.length) != block.checksum)
    return false;
  out.assign(block.data, block.length);
  return true;
}

// Battery voltage and charge guess from before the sleep, to notice charging while asleep
struct Battery {
  uint32_t magic;
  float volts;
  bool charging;
};
static RTC_NOINIT_ATTR Battery battery;

inline void save_battery(float volts, bool charging) { battery = {MAGIC + 1, volts, charging}; }

inline bool load_battery(float &volts, bool &charging) {
  if (battery.magic != MAGIC + 1) return false;
  volts = battery.volts;
  charging = battery.charging;
  return true;
}

}  // namespace rtc_store
