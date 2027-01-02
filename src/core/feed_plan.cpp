#include "feed_plan.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

#include <algorithm>

const char* feed_provider_name(FeedProvider provider) {
  return provider == FeedProvider::AdsbFi ? "adsb.fi" : provider == FeedProvider::AdsbLol ? "adsb.lol" : "local";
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
  if (provider == FeedProvider::Local) {
    out[0] = '\0';   // feed_local_url() has the address: it is the owner's to give
  } else if (provider == FeedProvider::AdsbFi) {
    snprintf(out, size, "https://opendata.adsb.fi/api/v3/lat/%.4f/lon/%.4f/dist/%d", lat, lon,
             radius_nm);
  } else {
    snprintf(out, size, "https://api.adsb.lol/v2/point/%.4f/%.4f/%d", lat, lon, radius_nm);
  }
}

bool feed_local_clean(const char* typed, char* out, size_t size, const char** why) {
  const char* reason = nullptr;
  const char* p = typed != nullptr ? typed : "";
  while (*p == ' ') ++p;
  if (strncasecmp(p, "https://", 8) == 0) {
    reason = "Only http:// receivers can be read";
  } else if (strncasecmp(p, "http://", 7) == 0) {
    p += 7;
  }
  size_t n = 0;
  bool path = false;
  for (; reason == nullptr && *p != '\0'; ++p) {
    const unsigned char c = static_cast<unsigned char>(*p);
    if (c == ' ') continue;
    const bool ok = isalnum(c) || c == '.' || c == '-' || c == '_' || c == ':' || c == '/' || c == '~';
    if (!ok) {
      reason = "Letters, digits and . - _ : / only";
    } else if (n + 1 >= size) {
      reason = "That address is too long";
    } else {
      path = path || c == '/';
      // Names are not case sensitive; a path may be.
      out[n++] = path ? static_cast<char>(c) : static_cast<char>(tolower(c));
    }
  }
  if (reason == nullptr) {
    // "host/" is the host.
    while (n > 0 && out[n - 1] == '/' && strchr(out, '/') == out + n - 1) --n;
    out[n] = '\0';
    if (n == 0 || out[0] == '/' || out[0] == ':') reason = "Type the receiver's name or address";
  }
  if (why != nullptr) *why = reason != nullptr ? reason : "";
  return reason == nullptr;
}

void feed_local_url(const char* host, char* out, size_t size) {
  snprintf(out, size, "http://%s%s", host, strchr(host, '/') != nullptr ? "" : "/data/aircraft.json");
}

void feed_trim(std::vector<AircraftFix>* fixes, geo::LatLon home, int radius_nm, size_t most) {
  fixes->erase(std::remove_if(fixes->begin(), fixes->end(),
                              [&](const AircraftFix& fix) {
                                return geo::distance_nm(home, {fix.lat, fix.lon}) > radius_nm;
                              }),
               fixes->end());
  if (most == 0 || fixes->size() <= most) return;
  // Too many to hold: the nearest are the ones to keep, not the first listed.
  std::vector<std::pair<float, size_t>> order;
  order.reserve(fixes->size());
  for (size_t i = 0; i < fixes->size(); ++i)
    order.push_back({static_cast<float>(geo::distance_nm(home, {(*fixes)[i].lat, (*fixes)[i].lon})), i});
  std::nth_element(order.begin(), order.begin() + most, order.end());
  std::vector<bool> keep(fixes->size(), false);
  for (size_t i = 0; i < most; ++i) keep[order[i].second] = true;
  size_t at = 0;
  fixes->erase(std::remove_if(fixes->begin(), fixes->end(), [&](const AircraftFix&) { return !keep[at++]; }),
               fixes->end());
}

FeedProvider feed_wide(FeedProvider provider) {
  return provider == FeedProvider::Local ? FeedProvider::AdsbFi : provider;
}

FeedProvider FeedPlan::provider(const Settings& settings, uint32_t now_ms) const {
  if (settings.feed == FeedChoice::Local) {
    // No address yet, or the receiver has stopped answering: adsb.fi meanwhile.
    if (settings.local_host[0] == '\0') return FeedProvider::AdsbFi;
    if (on_fallback_ && now_ms - fallback_since_ms_ < kReturnAfterMs) return FeedProvider::AdsbFi;
    return FeedProvider::Local;
  }
  if (settings.feed == FeedChoice::AdsbFi) {
    return FeedProvider::AdsbFi;
  }
  if (lol_spent(now_ms)) {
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

bool FeedPlan::lol_spent(uint32_t now_ms) const {
  return lol_spent_ && now_ms - lol_spent_at_ms_ < lol_spent_for_ms_;
}

void FeedPlan::succeeded(const Settings& settings, FeedProvider provider) {
  failures_ = 0;
  slow_down_ = false;
  failed_feeds_ = 0;
  // A good answer from the first choice ends the fallback; one from the
  // stand-in keeps it going until it is time to try the first choice again.
  const FeedProvider first = settings.feed == FeedChoice::Local ? FeedProvider::Local : FeedProvider::AdsbFi;
  if (provider == first) {
    on_fallback_ = false;
  }
}

void FeedPlan::failed(const Settings& settings, FeedProvider provider, int http_status,
                      uint32_t now_ms, uint32_t retry_after_s) {
  if (provider == FeedProvider::AdsbLol && http_status == 429) {
    // Its allowance is a day's, so asking again in a minute only spends more
    // of nothing. Leave it until it said, or an hour when it did not say, and
    // carry on at once with adsb.fi.
    uint32_t wait_s = retry_after_s ? retry_after_s : 3600;
    if (wait_s < 60) wait_s = 60;
    if (wait_s > 24 * 3600) wait_s = 24 * 3600;
    lol_spent_ = true;
    lol_spent_at_ms_ = now_ms;
    lol_spent_for_ms_ = wait_s * 1000u;
    failures_ = 0;
    slow_down_ = false;
    return;
  }
  ++failures_;
  failed_feeds_ |= static_cast<uint8_t>(1u << static_cast<unsigned>(provider));
  slow_down_ = http_status == 429;
  const bool first_choice = (settings.feed == FeedChoice::Automatic && provider == FeedProvider::AdsbFi) ||
                            (settings.feed == FeedChoice::Local && provider == FeedProvider::Local);
  if (first_choice && failures_ >= kSwitchAfter) {
    // Move over (or, if the trial of adsb.fi just failed again, stay over).
    on_fallback_ = true;
    fallback_since_ms_ = now_ms;
    failures_ = 0;
  }
}

uint32_t FeedPlan::wait_ms(const Settings& settings, FeedProvider provider) const {
  const uint32_t least_s = provider == FeedProvider::Local ? kLocalLeastPollS : kOnlineLeastPollS;
  uint32_t wait = (settings.poll_s < least_s ? least_s : settings.poll_s) * 1000u;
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

void feed_trouble(FeedProvider last, uint8_t failed, const char* error, bool low_memory, char* out,
                  size_t size) {
  if (low_memory) {
    snprintf(out, size, "Cannot connect: memory low");
    return;
  }
  const char* why = error != nullptr && error[0] != '\0' ? error : "no answer";
  failed |= static_cast<uint8_t>(1u << static_cast<unsigned>(last));
  const bool fi = failed & (1u << static_cast<unsigned>(FeedProvider::AdsbFi));
  const bool lol = failed & (1u << static_cast<unsigned>(FeedProvider::AdsbLol));
  const bool local = failed & (1u << static_cast<unsigned>(FeedProvider::Local));
  if (local && fi) {
    snprintf(out, size, "Cannot reach your receiver or adsb.fi (%s)", why);
  } else if (fi && lol) {
    snprintf(out, size, "Cannot reach adsb.fi or adsb.lol (%s)", why);
  } else if (last == FeedProvider::Local) {
    snprintf(out, size, "Your receiver is not answering (%s)", why);
  } else {
    snprintf(out, size, "%s is not answering (%s)", feed_provider_name(last), why);
  }
}
