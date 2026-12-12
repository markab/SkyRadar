// Invented traffic for the simulator and the screenshots: a fixed cast flying
// straight lines around a home point, including a military transport that
// crosses the alert circle and, on request, an emergency.

#pragma once

#include <stdint.h>

#include <vector>

#include "aircraft.h"

struct MockOptions {
  bool emergency = false;   // one aircraft squawks 7700
};

// The picture `elapsed_s` seconds into the scenario, as a feed would report it.
void mock_traffic(geo::LatLon home, double elapsed_s, const MockOptions& options,
                  std::vector<AircraftFix>* out);

// Invented lookup results for the mock cast, so the detail card is not empty.
struct MockLookup {
  const char* flight;
  const char* operator_name;
  const char* type_name;
  const char* from_code;
  const char* from_name;
  const char* to_code;
  const char* to_name;
};
const MockLookup* mock_lookup(const char* flight);
