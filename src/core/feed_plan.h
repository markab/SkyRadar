// Which feed to ask, for how wide a circle, and how long to wait after a
// failure. No networking here: the panel and the simulator both do what this
// says, and the self-test checks it.

#pragma once

#include <stddef.h>
#include <stdint.h>

#include <vector>

#include "aircraft.h"
#include "geo.h"
#include "settings_model.h"

enum class FeedProvider : uint8_t { AdsbFi = 0, AdsbLol = 1, Local = 2 };

const char* feed_provider_name(FeedProvider provider);

// The circle to ask for: what the scope shows, or the military alert range if
// that is wider, with a margin so aircraft are known before they come in to
// view. The feeds take no more than 250 nm.
int feed_radius_nm(const Settings& settings);

// The address to read for a place and a radius.
void feed_url(FeedProvider provider, double lat, double lon, int radius_nm, char* out, size_t size);

// The owner's own receiver. What was typed, tidied into what is kept: no
// "http://", no spaces. False, with a reason, when it cannot be used.
bool feed_local_clean(const char* typed, char* out, size_t size, const char** why);
// The address to read: http://<host>/data/aircraft.json, or the path given.
void feed_local_url(const char* host, char* out, size_t size);
// A receiver sends everything it hears, however far away. Drops what lies
// beyond `radius_nm` of home, as the feeds do on their side.
// As many aircraft as are kept from one reply: the store holds 512, and some
// of those are ones this reply no longer lists.
static constexpr size_t kFeedMost = 500;

// Drops what lies beyond the radius and then, when `most` is not 0, all but
// the nearest `most`.
void feed_trim(std::vector<AircraftFix>* fixes, geo::LatLon home, int radius_nm, size_t most = 0);
// For asking about one flight anywhere, which a receiver at home cannot answer.
FeedProvider feed_wide(FeedProvider provider);

// Chooses the feed and paces the polling. One of these lives in the poll task.
constexpr uint16_t kOnlineLeastPollS = 5;
constexpr uint16_t kLocalLeastPollS = 2;

class FeedPlan {
 public:
  // Which feed to ask now.
  FeedProvider provider(const Settings& settings, uint32_t now_ms) const;

  // Tell it how each poll went. `http_status` is 0 when there was no answer.
  void succeeded(const Settings& settings, FeedProvider provider);
  // `retry_after_s` is the feed's Retry-After on a 429, or 0 when it gave none.
  void failed(const Settings& settings, FeedProvider provider, int http_status, uint32_t now_ms,
              uint32_t retry_after_s = 0);

  // adsb.lol has said its daily allowance is spent (it gives 500 requests a
  // day without a key: forty minutes at one every five seconds). Until the
  // time it named, adsb.fi is read instead, whatever the choice of feed.
  bool lol_spent(uint32_t now_ms) const;

  // How long to wait before the next poll: the owner's interval when all is
  // well, longer after failures, a minute at least when the feed said to slow down.
  // The public feeds are never read more often than every 5 s, whatever is
  // set; the owner's own receiver may be read every 2 s.
  uint32_t wait_ms(const Settings& settings, FeedProvider provider = FeedProvider::AdsbFi) const;

  uint32_t failures() const { return failures_; }
  // Which feeds have failed since the last good reading: a bit for each
  // FeedProvider, 1 << provider.
  uint8_t failed_feeds() const { return failed_feeds_; }

 private:
  // After this many failures in a row on adsb.fi, Automatic moves to adsb.lol
  // (and Local moves from the receiver to adsb.fi)...
  static constexpr uint32_t kSwitchAfter = 3;
  // ...and goes back to try the first choice after this long.
  static constexpr uint32_t kReturnAfterMs = 5 * 60 * 1000;

  uint32_t failures_ = 0;        // in a row, on whichever feed
  bool slow_down_ = false;       // the last failure was a 429
  bool on_fallback_ = false;
  uint32_t fallback_since_ms_ = 0;
  bool lol_spent_ = false;
  uint32_t lol_spent_at_ms_ = 0, lol_spent_for_ms_ = 0;
  uint8_t failed_feeds_ = 0;
};

// The banner's words when readings have stopped. `last` is the feed asked
// last, `failed` FeedPlan::failed_feeds(), `error` why the last one failed.
// `low_memory` when the panel could not open a connection for want of memory:
// then no feed is to blame. Several feeds failing at once is most likely the
// panel's own connection, so it says it cannot reach them rather than blaming
// the last.
void feed_trouble(FeedProvider last, uint8_t failed, const char* error, bool low_memory, char* out,
                  size_t size);
