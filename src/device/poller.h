// The network task: reads the aircraft feed every few seconds and answers
// route lookups, on core 0, so the screen never waits for the internet.
//
// The UI thread asks with the take calls below; nothing here touches LVGL.

#pragma once

#include <stdint.h>

#include <vector>

#include "core/aircraft.h"
#include "core/feed_plan.h"
#include "core/follow.h"
#include "core/lookup.h"
#include "core/photo.h"
#include "core/rain.h"

struct PollStatus {
  bool ever_ok = false;
  uint32_t last_ok_ms = 0;          // millis() at the last good reading
  uint32_t failures = 0;            // in a row
  FeedProvider provider = FeedProvider::AdsbFi;  // the feed last asked
  char last_error[32] = "";         // why the last reading failed; "" after a good one
  uint8_t failed_feeds = 0;         // FeedPlan::failed_feeds(): which have failed since a good one
  bool low_memory = false;          // the last failure was for want of internal memory
  int aircraft = 0;                 // in the last good reading
  uint32_t last_bytes = 0;          // its size
  uint32_t last_took_ms = 0;        // and how long it took
};

void poller_begin();

// The network jobs, for the record of internal RAM each has kept.
enum class NetJob : uint8_t { Reading, Follow, Lookup, Photo, Rain, Update, Count };
// What each kind has kept of internal RAM since start-up, in bytes (negative:
// it gave back more than it took), and the job running now (Count: none).
void poller_job_memory(int32_t kept[static_cast<int>(NetJob::Count)], NetJob* running);

// The aircraft of a reading the caller has not had yet. False when there is
// nothing new since the last call.
bool poller_take(std::vector<AircraftFix>* out);

PollStatus poller_status();

// Read again now rather than at the next interval: the home or range changed.
void poller_wake();

// Stop reading the feed (and a followed flight) while nobody can see it and no
// alert is wanted; lookups and update checks carry on. Reading starts again
// at once when the pause ends.
void poller_set_paused(bool paused);

// Ask who flies an aircraft and where it is going. One at a time: a second
// request replaces one not yet started.
void poller_request_lookup(uint32_t hex, const char* flight);

// Fetch and decode the photograph of an aircraft, to fit a box of this size.
// One at a time, like lookups.
// Rain radar for these tiles. Answered through poller_take_rain(), and only
// when what was fetched is newer than what was last handed over. Ignored
// while the poller is paused.
void poller_request_rain(const RainPlan& plan);
bool poller_take_rain(RainMap* out);
void poller_request_photo(uint32_t hex, int box_w, int box_h);

// The photograph, once: the caller owns the pixels. An image with no pixels
// means there is none. False when nothing has arrived since the last call.
bool poller_take_photo(uint32_t* hex, PhotoImage* out);

// Find one flight anywhere and keep asking where it is. While this is on, the
// aircraft near home are not read: one stream of requests, not two.
// A `hex` other than 0 is followed as it is, with no search.
void poller_follow_start(const char* query, uint32_t hex);
void poller_follow_stop();
// What has been learnt about the followed flight since the last call, one
// report at a time. False when there is nothing new.
bool poller_take_follow(FollowReport* out);

// The answer to a lookup, once. False when none has arrived since the last call.
bool poller_take_lookup(uint32_t* hex, LookupInfo* out);
