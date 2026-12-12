// Which feed to ask, for how wide a circle, and how long to wait after a
// failure. No networking here: the panel and the simulator both do what this
// says, and the self-test checks it.

#pragma once

#include <stddef.h>
#include <stdint.h>

#include "settings_model.h"

enum class FeedProvider : uint8_t { AdsbFi = 0, AdsbLol = 1 };

const char* feed_provider_name(FeedProvider provider);

// The circle to ask for: what the scope shows, or the military alert range if
// that is wider, with a margin so aircraft are known before they come in to
// view. The feeds take no more than 250 nm.
int feed_radius_nm(const Settings& settings);

// The address to read for a place and a radius.
void feed_url(FeedProvider provider, double lat, double lon, int radius_nm, char* out, size_t size);

// Chooses the feed and paces the polling. One of these lives in the poll task.
class FeedPlan {
 public:
  // Which feed to ask now.
  FeedProvider provider(const Settings& settings, uint32_t now_ms) const;

  // Tell it how each poll went. `http_status` is 0 when there was no answer.
  void succeeded(FeedProvider provider);
  void failed(const Settings& settings, FeedProvider provider, int http_status, uint32_t now_ms);

  // How long to wait before the next poll: the owner's interval when all is
  // well, longer after failures, a minute at least when the feed said to slow down.
  uint32_t wait_ms(const Settings& settings) const;

  uint32_t failures() const { return failures_; }

 private:
  // After this many failures in a row on adsb.fi, Automatic moves to adsb.lol...
  static constexpr uint32_t kSwitchAfter = 3;
  // ...and goes back to try adsb.fi after this long.
  static constexpr uint32_t kReturnAfterMs = 5 * 60 * 1000;

  uint32_t failures_ = 0;        // in a row, on whichever feed
  bool slow_down_ = false;       // the last failure was a 429
  bool on_fallback_ = false;
  uint32_t fallback_since_ms_ = 0;
};
