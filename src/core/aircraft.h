// One aircraft as the feeds describe it, and the store that keeps the current
// picture between polls. Plain C++, shared by the device and the simulator.

#pragma once

#include <stdint.h>

#include <vector>

#include "geo.h"

static constexpr int32_t kAltUnknown = INT32_MIN;
static constexpr uint16_t kSquawkNone = 0xFFFF;

// What a parser hands over for one "ac" entry. Missing fields keep these
// defaults: the feeds omit a key rather than send a null.
struct AircraftFix {
  uint32_t hex = 0;
  char flight[9] = "";    // callsign, trimmed
  char reg[12] = "";      // registration ("r")
  char type[6] = "";      // ICAO type ("t")
  char desc[40] = "";     // long type name ("desc"), adsb.fi only
  char category[3] = "";  // what the aircraft says it is ("A3" large, "A7" helicopter)
  double lat = 0, lon = 0;
  bool has_pos = false;
  int32_t alt_ft = kAltUnknown;
  int32_t sel_alt_ft = kAltUnknown;   // the altitude dialled into the autopilot ("nav_altitude_mcp"), where sent
  bool on_ground = false;
  float track = -1;       // degrees true, -1 unknown
  float gs = -1;          // knots, -1 unknown
  float vs = 0;           // feet per minute
  uint16_t squawk = kSquawkNone;
  bool military = false;  // dbFlags bit 0
  float seen_pos = 0;     // seconds since the position was heard
};

struct TrailPoint {
  float lat, lon;
  int32_t alt_ft;
  uint32_t ms;
};

struct Aircraft : AircraftFix {
  uint32_t fix_ms = 0;     // our clock when the position was valid
  uint32_t seen_ms = 0;    // our clock at the last poll that listed it
  uint32_t first_ms = 0;
  float dist_nm = 0;       // from home, at the last fix
  float brg = 0;           // from home, degrees true
  // A short tail for everything on the scope: newest last.
  static constexpr int kTrail = 24;
  TrailPoint trail[kTrail];
  uint8_t trail_len = 0;

  bool emergency() const { return squawk == 7500 || squawk == 7600 || squawk == 7700; }
  const char* label() const { return flight[0] ? flight : (reg[0] ? reg : "------"); }

  // Dead reckoning: the last fix carried forward along its track at its
  // ground speed, for at most 30 s. Keeps symbols moving between polls.
  geo::LatLon position_at(uint32_t now_ms) const;
};

class AircraftStore {
 public:
  static constexpr int kCapacity = 512;
  static constexpr uint32_t kExpireMs = 60000;
  static constexpr int kTrackCapacity = 2048;

  void set_home(geo::LatLon home);
  geo::LatLon home() const { return home_; }

  // Merges one successful poll. `now_ms` is our clock at the reply.
  void apply(const std::vector<AircraftFix>& fixes, uint32_t now_ms);
  void clear();

  const std::vector<Aircraft>& all() const { return list_; }  // sorted by distance
  const Aircraft* find(uint32_t hex) const;

  // The aircraft whose full track is kept (the selected or tracked one).
  // Changing it starts the long track from that aircraft's short tail.
  void set_focus(uint32_t hex);
  uint32_t focus() const { return focus_; }
  const std::vector<TrailPoint>& focus_track() const { return track_; }

  uint32_t generation() const { return generation_; }

 private:
  geo::LatLon home_{0, 0};
  std::vector<Aircraft> list_;
  uint32_t focus_ = 0;
  std::vector<TrailPoint> track_;
  uint32_t generation_ = 0;
};

uint32_t parse_hex(const char* text);
void format_hex(uint32_t hex, char out[8]);
