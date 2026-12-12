// The time zones the panel offers: the name that is saved, what the sheet
// calls it, and the POSIX rule the C library needs to turn UTC into local time.

#pragma once

#include <string.h>

struct TimeZone {
  const char* id;     // saved in settings
  const char* label;  // shown on the sheet
  const char* posix;  // for setenv("TZ")
};

static constexpr TimeZone kTimeZones[] = {
    {"Europe/London", "London", "GMT0BST,M3.5.0/1,M10.5.0"},
    {"Europe/Dublin", "Dublin", "IST-1GMT0,M10.5.0,M3.5.0/1"},
    {"Europe/Lisbon", "Lisbon", "WET0WEST,M3.5.0/1,M10.5.0"},
    {"Atlantic/Reykjavik", "Reykjavik", "GMT0"},
    {"Europe/Paris", "Central Europe", "CET-1CEST,M3.5.0,M10.5.0/3"},
    {"Europe/Athens", "Eastern Europe", "EET-2EEST,M3.5.0/3,M10.5.0/4"},
    {"Etc/UTC", "UTC", "UTC0"},
    {"America/New_York", "US Eastern", "EST5EDT,M3.2.0,M11.1.0"},
    {"America/Chicago", "US Central", "CST6CDT,M3.2.0,M11.1.0"},
    {"America/Denver", "US Mountain", "MST7MDT,M3.2.0,M11.1.0"},
    {"America/Los_Angeles", "US Pacific", "PST8PDT,M3.2.0,M11.1.0"},
    {"Australia/Sydney", "Sydney", "AEST-10AEDT,M10.1.0,M4.1.0/3"},
};
static constexpr int kTimeZoneCount = sizeof(kTimeZones) / sizeof(kTimeZones[0]);

// The table index for a saved name; London when it is not one of them.
inline int timezone_index(const char* id) {
  for (int i = 0; i < kTimeZoneCount; ++i) {
    if (strcmp(kTimeZones[i].id, id) == 0) {
      return i;
    }
  }
  return 0;
}
