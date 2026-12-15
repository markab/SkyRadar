// Finding one flight anywhere in the world and following it.
//
// The feeds answer "where is this callsign, registration or address?" as well
// as "what is near me?". They hear aircraft through volunteer receivers on the
// ground, so a flight over an ocean drops out of them; while it is out, its
// place is estimated along its route from where and how fast it was last seen.
//
// No networking here: the panel and the simulator hand over something that can
// fetch an address, and the self-test hands over a fake.

#pragma once

#include <stddef.h>
#include <stdint.h>

#include <vector>

#include "aircraft.h"
#include "feed_plan.h"
#include "geo.h"

// Fetches an address. Returns the HTTP status, 0 when there was no answer.
// The body stays valid until the next get().
class Fetcher {
 public:
  virtual ~Fetcher() {}
  virtual int get(const char* url, const char** body, size_t* length) = 0;
};

enum class SearchKind : uint8_t { Callsign, Registration, Hex };

// What was typed, tidied: capitals, no spaces, at most 8 characters of
// letters, digits and '-'. False when nothing usable is left.
bool search_clean(const char* typed, char* out, size_t size);

// "BA117", "U2 2153": an airline's two-character code and a number, as on a
// ticket, rather than the callsign the flight is flown under.
bool search_is_flight_number(const char* query);

void search_url(FeedProvider provider, SearchKind kind, const char* text, char* out, size_t size);

enum class SearchResult : uint8_t { Found, NotFound, Failed };

// Looks for a flight: as a callsign, then (for a flight number) as the callsign
// the route database says it is flown under, then as a registration, then as a
// 24-bit address. `query` is already clean. Failed means a feed did not answer.
SearchResult flight_search(const char* query, FeedProvider provider, Fetcher& fetcher,
                           AircraftFix* out);

// Where a flight already found is now. NotFound: the feed answered, and does
// not hear it.
SearchResult flight_refresh(uint32_t hex, FeedProvider provider, Fetcher& fetcher,
                            AircraftFix* out);

// What the network side tells the screen about the flight being followed.
struct FollowReport {
  enum Kind : uint8_t { Found, NotFound, Failed, Fix, Missed } kind = NotFound;
  AircraftFix fix;
};

class FlightFollow {
 public:
  enum class State : uint8_t {
    Off,
    Searching,
    NotFound,   // nothing by that name is in the air
    Failed,     // the feed could not be asked
    Live,       // heard within the last minute and a half
    Estimated,  // not heard: placed along its route
    Arrived,    // the estimate has reached the destination
    Lost,       // not heard, and no longer worth guessing
    Landed,     // last heard on the ground
  };

  static constexpr uint32_t kLiveMs = 90 * 1000;
  // With no destination known the last heading is only trusted this long.
  static constexpr uint32_t kBlindMs = 30 * 60 * 1000;
  static constexpr int kTrackCapacity = 2048;

  void set_home(geo::LatLon home) { home_ = home; }

  void start(const char* query);
  // Follow an aircraft that is already on the radar: no search, and the track
  // held for it comes along.
  void adopt(const Aircraft& aircraft, const std::vector<TrailPoint>& track, uint32_t now_ms);
  void stop();
  void report(const FollowReport& report, uint32_t now_ms);
  // The route, once it is known. An end that is not known is left out.
  void set_route(bool has_from, geo::LatLon from, const char* from_code, bool has_to,
                 geo::LatLon to, const char* to_code);

  State state(uint32_t now_ms) const;
  bool has_aircraft() const { return found_; }
  const char* query() const { return query_; }
  // The last fix, with its distance and bearing from home.
  const Aircraft& aircraft() const { return ac_; }
  uint32_t hex() const { return found_ ? ac_.hex : 0; }

  // Where it is, or is thought to be.
  geo::LatLon position_at(uint32_t now_ms) const;
  // How long since it was heard.
  uint32_t silent_ms(uint32_t now_ms) const { return now_ms - ac_.fix_ms; }
  const std::vector<TrailPoint>& track() const { return track_; }

  bool has_from() const { return has_from_; }
  bool has_to() const { return has_to_; }
  geo::LatLon from() const { return from_; }
  geo::LatLon to() const { return to_; }
  const char* from_code() const { return from_code_; }
  const char* to_code() const { return to_code_; }

  // Distance left to the destination, -1 when it is not known.
  double to_go_nm(uint32_t now_ms) const;
  // 0..1 of the way, -1 when either end is not known.
  double progress(uint32_t now_ms) const;
  // Minutes left at the speed last seen, -1 when it cannot be said.
  int minutes_left(uint32_t now_ms) const;

 private:
  void take(const AircraftFix& fix, uint32_t now_ms);
  double cruise_kt() const;

  geo::LatLon home_{0, 0};
  State phase_ = State::Off;   // Off, Searching, NotFound, Failed, or Live for "found"
  bool found_ = false;
  char query_[12] = "";
  Aircraft ac_;
  std::vector<TrailPoint> track_;
  bool has_from_ = false, has_to_ = false;
  geo::LatLon from_{0, 0}, to_{0, 0};
  char from_code_[5] = "", to_code_[5] = "";
};

// The whole-route view's frame: centred on the middle of the great circle
// between the two airports, and wide enough (from the centre to the ring) to
// hold both of them and the aircraft, with a margin. The aircraft counts so
// that a flight well off the route on record is still in the picture.
void follow_route_frame(geo::LatLon from, geo::LatLon to, geo::LatLon aircraft, geo::LatLon* centre,
                        uint16_t* range_nm);
