// What is looked up when an aircraft is opened: who flies it, what it is, and
// where the flight is going. Asked of adsbdb.com, once for each aircraft.

#pragma once

#include <stddef.h>
#include <stdint.h>

struct LookupInfo {
  enum State : uint8_t { kNone, kLoading, kReady, kNotFound } state = kNone;
  char operator_name[40] = "";
  char type_name[44] = "";
  char from_code[5] = "", from_name[28] = "";
  char to_code[5] = "", to_name[28] = "";
  // Where the two airports are, when the route gave them.
  bool has_from = false, has_to = false;
  float from_lat = 0, from_lon = 0, to_lat = 0, to_lon = 0;
  // The callsign the flight is flown under ("BAW117" for flight number "BA117").
  char callsign_icao[9] = "";
};

// The two addresses asked, in order. The first knows the airframe and, given a
// callsign, the route; the second is asked when the airframe is not known.
// Returns false when there is nothing to ask with (no callsign for the second).
bool lookup_url_aircraft(uint32_t hex, const char* flight, char* out, size_t size);
bool lookup_url_callsign(const char* flight, char* out, size_t size);

// Reads either reply. kReady when it named an operator, a type or a route;
// kNotFound otherwise, including for a body that is not the JSON expected.
LookupInfo lookup_parse(const char* body, size_t length);
