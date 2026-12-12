#include "feed_plan.h"

#include <stdio.h>

const char* feed_provider_name(FeedProvider provider) {
  return provider == FeedProvider::AdsbFi ? "adsb.fi" : "adsb.lol";
}

int feed_radius_nm(const Settings& settings) {
  int reach = settings.range_nm;
  if (settings.al_mil && settings.al_mil_nm > reach) {
    reach = settings.al_mil_nm;
  }
  const int radius = reach + reach / 5 + 2;
  return radius > 250 ? 250 : radius;
}

void feed_url(FeedProvider provider, double lat, double lon, int radius_nm, char* out,
              size_t size) {
  if (provider == FeedProvider::AdsbFi) {
    snprintf(out, size, "https://opendata.adsb.fi/api/v3/lat/%.4f/lon/%.4f/dist/%d", lat, lon,
             radius_nm);
  } else {
    snprintf(out, size, "https://api.adsb.lol/v2/point/%.4f/%.4f/%d", lat, lon, radius_nm);
  }
}

FeedProvider FeedPlan::provider(const Settings& settings, uint32_t now_ms) const {
  if (settings.feed == FeedChoice::AdsbFi) {
    return FeedProvider::AdsbFi;
  }
  if (settings.feed == FeedChoice::AdsbLol) {
    return FeedProvider::AdsbLol;
  }
  if (on_fallback_ && now_ms - fallback_since_ms_ < kReturnAfterMs) {
    return FeedProvider::AdsbLol;
  }
  return FeedProvider::AdsbFi;
}

void FeedPlan::succeeded(FeedProvider provider) {
  failures_ = 0;
  slow_down_ = false;
  // A good answer from adsb.fi ends the fallback; one from adsb.lol keeps it
  // going until it is time to try adsb.fi again.
  if (provider == FeedProvider::AdsbFi) {
    on_fallback_ = false;
  }
}

void FeedPlan::failed(const Settings& settings, FeedProvider provider, int http_status,
                      uint32_t now_ms) {
  ++failures_;
  slow_down_ = http_status == 429;
  if (settings.feed == FeedChoice::Automatic && provider == FeedProvider::AdsbFi &&
      failures_ >= kSwitchAfter) {
    // Move over (or, if the trial of adsb.fi just failed again, stay over).
    on_fallback_ = true;
    fallback_since_ms_ = now_ms;
    failures_ = 0;
  }
}

uint32_t FeedPlan::wait_ms(const Settings& settings) const {
  uint32_t wait = settings.poll_s < 2 ? 2000u : settings.poll_s * 1000u;
  // Double for each failure in a row, to a minute: a feed in trouble is not
  // helped by being asked more often, and adsb.fi counts errors against the asker.
  for (uint32_t i = 0; i < failures_ && wait < 60000; ++i) {
    wait *= 2;
  }
  if (wait > 60000 || slow_down_) {
    wait = 60000;
  }
  return wait;
}
