#include "aircraft.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>

geo::LatLon Aircraft::position_at(uint32_t now_ms) const {
  if (gs < 30 || track < 0 || on_ground) return {lat, lon};
  uint32_t age_ms = now_ms - fix_ms;
  if (age_ms > 0x7FFFFFFFu) age_ms = 0;  // fix is in our future: clock wrapped
  if (age_ms > 30000) age_ms = 30000;
  const double nm = gs * (age_ms / 3600000.0);
  return geo::destination({lat, lon}, track, nm);
}

void AircraftStore::set_home(geo::LatLon home) {
  home_ = home;
  for (Aircraft& ac : list_) {
    ac.dist_nm = static_cast<float>(geo::distance_nm(home_, {ac.lat, ac.lon}));
    ac.brg = static_cast<float>(geo::bearing_deg(home_, {ac.lat, ac.lon}));
  }
  ++generation_;
}

void AircraftStore::clear() {
  list_.clear();
  track_.clear();
  ++generation_;
}

const Aircraft* AircraftStore::find(uint32_t hex) const {
  for (const Aircraft& ac : list_)
    if (ac.hex == hex) return &ac;
  return nullptr;
}

void AircraftStore::set_focus(uint32_t hex) {
  if (hex == focus_) return;
  focus_ = hex;
  track_.clear();
  if (const Aircraft* ac = find(hex))
    for (int i = 0; i < ac->trail_len; ++i) track_.push_back(ac->trail[i]);
}

void AircraftStore::apply(const std::vector<AircraftFix>& fixes, uint32_t now_ms) {
  for (const AircraftFix& fix : fixes) {
    if (!fix.has_pos || fix.hex == 0) continue;
    Aircraft* ac = nullptr;
    for (Aircraft& have : list_)
      if (have.hex == fix.hex) { ac = &have; break; }
    if (!ac) {
      if (static_cast<int>(list_.size()) >= kCapacity) continue;
      list_.emplace_back();
      ac = &list_.back();
      ac->first_ms = now_ms;
    }
    // Not listed for a while (following a flight, or the screen was dark):
    // the old tail ends far from here, and joining the two would draw a long
    // straight line across the scope. Start the tail again.
    if (ac->trail_len > 0 && now_ms - ac->seen_ms > kExpireMs) {
      ac->trail_len = 0;
      if (ac->hex == focus_) track_.clear();
    }
    const bool moved = ac->trail_len == 0 || fabs(ac->lat - fix.lat) > 1e-5 ||
                       fabs(ac->lon - fix.lon) > 1e-5;
    // Keep what an earlier poll knew when this one leaves a field out.
    char reg[sizeof ac->reg], type[sizeof ac->type], desc[sizeof ac->desc], flight[sizeof ac->flight];
    memcpy(reg, ac->reg, sizeof reg);
    memcpy(type, ac->type, sizeof type);
    memcpy(desc, ac->desc, sizeof desc);
    memcpy(flight, ac->flight, sizeof flight);
    char category[sizeof ac->category];
    memcpy(category, ac->category, sizeof category);
    static_cast<AircraftFix&>(*ac) = fix;
    if (!ac->reg[0]) memcpy(ac->reg, reg, sizeof reg);
    if (!ac->type[0]) memcpy(ac->type, type, sizeof type);
    if (!ac->desc[0]) memcpy(ac->desc, desc, sizeof desc);
    if (!ac->flight[0]) memcpy(ac->flight, flight, sizeof flight);
    if (!ac->category[0]) memcpy(ac->category, category, sizeof category);

    const uint32_t age_ms = static_cast<uint32_t>(fix.seen_pos < 0 ? 0 : fix.seen_pos * 1000.0f);
    ac->fix_ms = now_ms - (age_ms > 60000 ? 60000 : age_ms);
    ac->seen_ms = now_ms;
    ac->dist_nm = static_cast<float>(geo::distance_nm(home_, {fix.lat, fix.lon}));
    ac->brg = static_cast<float>(geo::bearing_deg(home_, {fix.lat, fix.lon}));
    if (moved) {
      const TrailPoint point{static_cast<float>(fix.lat), static_cast<float>(fix.lon),
                             fix.on_ground ? 0 : fix.alt_ft, ac->fix_ms};
      if (ac->trail_len == Aircraft::kTrail) {
        memmove(ac->trail, ac->trail + 1, sizeof(TrailPoint) * (Aircraft::kTrail - 1));
        --ac->trail_len;
      }
      ac->trail[ac->trail_len++] = point;
      if (ac->hex == focus_) {
        if (static_cast<int>(track_.size()) >= kTrackCapacity) {
          // Full: keep every other point of the older half, so a long flight
          // loses detail far behind it rather than its beginning.
          std::vector<TrailPoint> thinned;
          thinned.reserve(kTrackCapacity);
          const size_t half = track_.size() / 2;
          for (size_t i = 0; i < track_.size(); ++i)
            if (i >= half || (i % 2) == 0) thinned.push_back(track_[i]);
          track_.swap(thinned);
        }
        track_.push_back(point);
      }
    }
  }
  list_.erase(std::remove_if(list_.begin(), list_.end(),
                             [&](const Aircraft& ac) { return now_ms - ac.seen_ms > kExpireMs; }),
              list_.end());
  std::sort(list_.begin(), list_.end(),
            [](const Aircraft& a, const Aircraft& b) { return a.dist_nm < b.dist_nm; });
  ++generation_;
}

uint32_t parse_hex(const char* text) {
  if (!text) return 0;
  if (*text == '~') ++text;  // non-ICAO address: still unique enough to key on
  return static_cast<uint32_t>(strtoul(text, nullptr, 16));
}

void format_hex(uint32_t hex, char out[8]) { snprintf(out, 8, "%06X", static_cast<unsigned>(hex & 0xFFFFFF)); }
