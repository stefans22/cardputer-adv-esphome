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

// Favorites and players need well below 6 KB. Raise only if RTC memory allows (8 KB RTC slow memory, shared).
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

// Time the device went to deep sleep (seconds of the system clock, which keeps running in deep sleep), so the next
// boot can report how long it slept. Taken once: a reset or power loss afterwards reports nothing.
struct SleepStart {
  uint32_t magic;
  int64_t seconds;
};
static RTC_NOINIT_ATTR SleepStart sleep_start;

inline void save_sleep_start(int64_t seconds) { sleep_start = {MAGIC + 2, seconds}; }

inline bool take_sleep_start(int64_t &seconds) {
  if (sleep_start.magic != MAGIC + 2) return false;
  seconds = sleep_start.seconds;
  sleep_start.magic = 0;
  return true;
}

}  // namespace rtc_store
