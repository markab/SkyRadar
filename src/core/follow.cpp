#include "follow.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "feed_parse.h"
#include "lookup.h"

bool search_clean(const char* typed, char* out, size_t size) {
  size_t n = 0;
  for (const char* p = typed; p != nullptr && *p != '\0'; ++p) {
    const unsigned char c = static_cast<unsigned char>(*p);
    if (c == ' ') {
      continue;
    }
    if (!isalnum(c) && c != '-') {
      return false;
    }
    if (n + 1 >= size || n >= 8) {
      return false;
    }
    out[n++] = static_cast<char>(toupper(c));
  }
  out[n] = '\0';
  return n >= 2;
}

bool search_is_flight_number(const char* query) {
  const size_t n = strlen(query);
  if (n < 3 || n > 7) {
    return false;
  }
  // The airline: two characters, at least one a letter ("BA", "U2", "5X").
  if (!isalnum(static_cast<unsigned char>(query[0])) ||
      !isalnum(static_cast<unsigned char>(query[1])) ||
      (!isalpha(static_cast<unsigned char>(query[0])) &&
       !isalpha(static_cast<unsigned char>(query[1])))) {
    return false;
  }
  // The number: up to four digits and perhaps one letter after them.
  size_t i = 2, digits = 0;
  while (i < n && isdigit(static_cast<unsigned char>(query[i]))) {
    ++i;
    ++digits;
  }
  if (digits < 1 || digits > 4) {
    return false;
  }
  if (i < n && isalpha(static_cast<unsigned char>(query[i]))) {
    ++i;
  }
  return i == n;
}

void search_url(FeedProvider provider, SearchKind kind, const char* text, char* out, size_t size) {
  const bool fi = feed_wide(provider) == FeedProvider::AdsbFi;
  const char* base = fi ? "https://opendata.adsb.fi/api/v2" : "https://api.airplanes.live/v2";
  const char* what = kind == SearchKind::Callsign ? "callsign"
                     : kind == SearchKind::Hex    ? "hex"
                     : fi                         ? "registration"
                                                  : "reg";
  snprintf(out, size, "%s/%s/%s", base, what, text);
}

namespace {

// One question to a feed. Found fills `out` with the entry that fits best.
SearchResult ask(FeedProvider provider, SearchKind kind, const char* text, Fetcher& fetcher,
                 AircraftFix* out) {
  char url[96];
  search_url(provider, kind, text, url, sizeof(url));
  const char* body = nullptr;
  size_t length = 0;
  if (fetcher.get(url, &body, &length) != 200 || body == nullptr) {
    return SearchResult::Failed;
  }
  std::vector<AircraftFix> fixes;
  const FeedParseResult parsed = feed_parse(body, length, &fixes);
  if (!parsed.ok) {
    return SearchResult::Failed;
  }
  const AircraftFix* best = nullptr;
  for (const AircraftFix& fix : fixes) {
    // The feed matches loosely; the one that is exactly what was asked wins.
    const bool exact = kind == SearchKind::Callsign       ? strcmp(fix.flight, text) == 0
                       : kind == SearchKind::Registration ? strcmp(fix.reg, text) == 0
                                                          : true;
    if (exact) {
      best = &fix;
      break;
    }
    if (best == nullptr) {
      best = &fix;
    }
  }
  if (best == nullptr) {
    return SearchResult::NotFound;
  }
  *out = *best;
  return SearchResult::Found;
}

bool is_hex6(const char* text) {
  if (strlen(text) != 6) {
    return false;
  }
  for (const char* p = text; *p != '\0'; ++p) {
    if (!isxdigit(static_cast<unsigned char>(*p))) {
      return false;
    }
  }
  return true;
}

}  // namespace

SearchResult flight_search(const char* query, FeedProvider provider, Fetcher& fetcher,
                           AircraftFix* out) {
  bool any_answer = false;
  auto attempt = [&](SearchKind kind, const char* text) {
    const SearchResult result = ask(provider, kind, text, fetcher, out);
    any_answer = any_answer || result != SearchResult::Failed;
    return result == SearchResult::Found;
  };

  const bool hyphen = strchr(query, '-') != nullptr;
  if (!hyphen && attempt(SearchKind::Callsign, query)) {
    return SearchResult::Found;
  }
  if (!hyphen && search_is_flight_number(query)) {
    // "BA117" is flown as "BAW117": the route database knows the airline's
    // callsign prefix. Airlines that fly under scrambled callsigns stay unfound.
    char url[96];
    const char* body = nullptr;
    size_t length = 0;
    if (lookup_url_callsign(query, url, sizeof(url)) && fetcher.get(url, &body, &length) == 200 &&
        body != nullptr) {
      const LookupInfo info = lookup_parse(body, length);
      if (info.callsign_icao[0] != '\0' && strcmp(info.callsign_icao, query) != 0 &&
          attempt(SearchKind::Callsign, info.callsign_icao)) {
        return SearchResult::Found;
      }
    }
  }
  if (attempt(SearchKind::Registration, query)) {
    return SearchResult::Found;
  }
  if (is_hex6(query) && attempt(SearchKind::Hex, query)) {
    return SearchResult::Found;
  }
  return any_answer ? SearchResult::NotFound : SearchResult::Failed;
}

SearchResult flight_refresh(uint32_t hex, FeedProvider provider, Fetcher& fetcher,
                            AircraftFix* out) {
  char text[8];
  snprintf(text, sizeof(text), "%06x", static_cast<unsigned>(hex & 0xFFFFFF));
  return ask(provider, SearchKind::Hex, text, fetcher, out);
}

// ------------------------------------------------------------ FlightFollow ---

void FlightFollow::start(const char* query) {
  stop();
  snprintf(query_, sizeof(query_), "%s", query);
  phase_ = State::Searching;
}

void FlightFollow::adopt(const Aircraft& aircraft, const std::vector<TrailPoint>& track,
                         uint32_t now_ms) {
  start(aircraft.label());
  FollowReport found;
  found.kind = FollowReport::Found;
  found.fix = aircraft;
  // How old its position is by our clock, as a feed would have said it.
  const uint32_t age_ms = now_ms - aircraft.fix_ms;
  found.fix.seen_pos = age_ms > 0x7FFFFFFFu ? 0 : age_ms / 1000.0f;
  report(found, now_ms);
  if (!track.empty()) {
    track_ = track;
    if (static_cast<int>(track_.size()) > kTrackCapacity) {
      track_.erase(track_.begin(), track_.end() - kTrackCapacity);
    }
  }
}

void FlightFollow::stop() {
  phase_ = State::Off;
  found_ = false;
  query_[0] = '\0';
  ac_ = Aircraft();
  track_.clear();
  has_from_ = has_to_ = false;
  from_code_[0] = to_code_[0] = '\0';
}

void FlightFollow::take(const AircraftFix& fix, uint32_t now_ms) {
  // Keep what an earlier answer knew when this one leaves a field out.
  const Aircraft before = ac_;
  static_cast<AircraftFix&>(ac_) = fix;
  if (found_) {
    if (ac_.reg[0] == '\0') memcpy(ac_.reg, before.reg, sizeof(ac_.reg));
    if (ac_.type[0] == '\0') memcpy(ac_.type, before.type, sizeof(ac_.type));
    if (ac_.desc[0] == '\0') memcpy(ac_.desc, before.desc, sizeof(ac_.desc));
    if (ac_.flight[0] == '\0') memcpy(ac_.flight, before.flight, sizeof(ac_.flight));
  } else {
    ac_.first_ms = now_ms;
  }
  found_ = true;
  phase_ = State::Live;

  // The feed says how old its position is: a flight out of coverage can be
  // listed for a while with a position minutes stale.
  const double age_s = fix.seen_pos < 0 ? 0 : fix.seen_pos;
  const uint32_t age_ms = age_s > 6 * 3600.0 ? 6u * 3600u * 1000u : static_cast<uint32_t>(age_s * 1000.0);
  const uint32_t fix_ms = now_ms - age_ms;
  ac_.seen_ms = now_ms;
  // A position older than the one held is no news.
  if (before.fix_ms != 0 && found_ && static_cast<int32_t>(fix_ms - before.fix_ms) < 0 &&
      before.hex == fix.hex) {
    ac_.lat = before.lat;
    ac_.lon = before.lon;
    ac_.fix_ms = before.fix_ms;
  } else {
    ac_.fix_ms = fix_ms;
  }
  ac_.dist_nm = static_cast<float>(geo::distance_nm(home_, {ac_.lat, ac_.lon}));
  ac_.brg = static_cast<float>(geo::bearing_deg(home_, {ac_.lat, ac_.lon}));

  const TrailPoint point{static_cast<float>(ac_.lat), static_cast<float>(ac_.lon),
                         ac_.on_ground ? 0 : ac_.alt_ft, ac_.fix_ms};
  if (!track_.empty()) {
    const TrailPoint& last = track_.back();
    if (geo::distance_nm({last.lat, last.lon}, {point.lat, point.lon}) < 0.3) {
      return;
    }
  }
  if (static_cast<int>(track_.size()) >= kTrackCapacity) {
    // Full: thin the older half, so a long flight keeps its beginning.
    std::vector<TrailPoint> thinned;
    thinned.reserve(kTrackCapacity);
    const size_t half = track_.size() / 2;
    for (size_t i = 0; i < track_.size(); ++i) {
      if (i >= half || (i % 2) == 0) thinned.push_back(track_[i]);
    }
    track_.swap(thinned);
  }
  track_.push_back(point);
}

void FlightFollow::report(const FollowReport& report, uint32_t now_ms) {
  if (phase_ == State::Off) {
    return;
  }
  switch (report.kind) {
    case FollowReport::Found:
    case FollowReport::Fix:
      take(report.fix, now_ms);
      break;
    case FollowReport::NotFound:
      if (!found_) phase_ = State::NotFound;
      break;
    case FollowReport::Failed:
      if (!found_) phase_ = State::Failed;
      break;
    case FollowReport::Missed:
      break;  // time does the rest: see state()
  }
}

void FlightFollow::set_route(bool has_from, geo::LatLon from, const char* from_code, bool has_to,
                             geo::LatLon to, const char* to_code) {
  has_from_ = has_from;
  has_to_ = has_to;
  from_ = from;
  to_ = to;
  snprintf(from_code_, sizeof(from_code_), "%s", has_from ? from_code : "");
  snprintf(to_code_, sizeof(to_code_), "%s", has_to ? to_code : "");
}

double FlightFollow::cruise_kt() const {
  // Last seen slow in a climb or with no speed at all: assume an airliner.
  return ac_.gs >= 250 ? ac_.gs : 440.0;
}

FlightFollow::State FlightFollow::state(uint32_t now_ms) const {
  if (!found_) {
    return phase_;
  }
  if (ac_.on_ground) {
    return State::Landed;
  }
  const uint32_t silent = silent_ms(now_ms);
  if (silent <= kLiveMs) {
    return State::Live;
  }
  if (has_to_) {
    const double flown = cruise_kt() * (silent / 3600000.0);
    return flown >= geo::distance_nm({ac_.lat, ac_.lon}, to_) ? State::Arrived : State::Estimated;
  }
  return silent <= kBlindMs ? State::Estimated : State::Lost;
}

geo::LatLon FlightFollow::position_at(uint32_t now_ms) const {
  const geo::LatLon last{ac_.lat, ac_.lon};
  if (!found_ || ac_.on_ground) {
    return last;
  }
  uint32_t silent = silent_ms(now_ms);
  if (silent > 0x7FFFFFFFu) {
    silent = 0;
  }
  if (silent <= kLiveMs) {
    if (ac_.gs < 30 || ac_.track < 0) {
      return last;
    }
    return geo::destination(last, ac_.track, ac_.gs * (silent / 3600000.0));
  }
  const double flown = cruise_kt() * (silent / 3600000.0);
  if (has_to_) {
    // Along the great circle to where it is going, and no further.
    const double left = geo::distance_nm(last, to_);
    if (flown >= left) {
      return to_;
    }
    return geo::destination(last, geo::bearing_deg(last, to_), flown);
  }
  if (ac_.track < 0) {
    return last;
  }
  const double limit = cruise_kt() * (kBlindMs / 3600000.0);
  return geo::destination(last, ac_.track, flown < limit ? flown : limit);
}

double FlightFollow::to_go_nm(uint32_t now_ms) const {
  if (!found_ || !has_to_) {
    return -1;
  }
  return geo::distance_nm(position_at(now_ms), to_);
}

double FlightFollow::progress(uint32_t now_ms) const {
  if (!found_ || !has_to_ || !has_from_) {
    return -1;
  }
  const double done = geo::distance_nm(from_, position_at(now_ms));
  const double left = to_go_nm(now_ms);
  if (done + left < 1) {
    return 1;
  }
  return done / (done + left);
}

int FlightFollow::minutes_left(uint32_t now_ms) const {
  const double left = to_go_nm(now_ms);
  if (left < 0 || ac_.on_ground) {
    return -1;
  }
  // Still climbing out with a long way to go: it will not stay this slow.
  double speed = cruise_kt();
  if (left > 300 && speed < 440) speed = 440;
  // A few minutes for the approach: nothing flies the straight line to the gate.
  return static_cast<int>(left / speed * 60.0 + 0.5) + (left > 40 ? 8 : 0);
}

void follow_route_frame(geo::LatLon from, geo::LatLon to, geo::LatLon aircraft, geo::LatLon* centre,
                        uint16_t* range_nm) {
  const double whole = geo::distance_nm(from, to);
  *centre = whole < 0.5 ? from : geo::destination(from, geo::bearing_deg(from, to), whole / 2);
  double reach = whole / 2;
  const double plane = geo::distance_nm(*centre, aircraft);
  if (plane > reach) reach = plane;
  reach *= 1.12;
  // Rounded up to a tidy figure, so the map does not redraw for every mile.
  const double step = reach < 100 ? 5 : reach < 1000 ? 25 : 100;
  reach = ceil(reach / step) * step;
  *range_nm = static_cast<uint16_t>(reach < 25 ? 25 : reach > 9000 ? 9000 : reach);
}
