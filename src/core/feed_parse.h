// Turns a readsb-style reply (adsb.fi, airplanes.live and a home receiver all serve the
// same shape) into AircraftFix records. Arduino-free, so the simulator and the
// self-tests run the very parser the panel does.

#pragma once

#include <stddef.h>

#include <vector>

#include "aircraft.h"

struct FeedParseResult {
  bool ok = false;         // the body was JSON with an aircraft array
  int total = 0;           // entries in the array
  int with_position = 0;   // entries kept
  double now_s = 0;        // the server's clock, seconds; 0 if absent
};

// Appends to `out`. Entries with no position are counted but not kept.
FeedParseResult feed_parse(const char* body, size_t length, std::vector<AircraftFix>* out);
