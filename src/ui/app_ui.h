// The main screen: scope on the left, panel on the right (list, aircraft
// detail or tracking), with the alert banner, edge bar and settings handle.
//
// Arduino-free. The host (the panel's main.cpp, or the simulator) owns the
// store, the settings and the alert engine, and tells this module when they
// change; this module tells the host what the owner asked for.

#pragma once

#include <lvgl.h>
#include <stdint.h>

#include "core/aircraft.h"
#include "core/alert_engine.h"
#include "core/follow.h"
#include "core/lookup.h"
#include "core/photo.h"
#include "core/rain.h"
#include "core/settings_model.h"


struct FeedStatus {
  const char* source = "";     // "adsb.fi"
  uint32_t last_ok_ms = 0;     // our clock at the last good poll, 0 = never
  bool wifi = true;
  bool problem = false;        // show the amber banner with `message`
  char message[64] = "";
};

struct AppHost {
  void (*request_lookup)(uint32_t hex, const char* flight);
  void (*settings_changed)();       // the UI changed a setting (range): save it
  void (*open_settings)();
  void (*play_cue)(uint8_t cue);    // SoundCue
  void (*wake_screen)();            // an alert wants the backlight
  // Fetch the photograph of an aircraft that was just opened. Answer with
  // app_ui_set_photo(), with an empty image when there is none.
  void (*request_photo)(uint32_t hex);
  // Find a flight anywhere and keep asking where it is, in place of the
  // aircraft near home, until told to stop. `query` is already tidied.
  // Answer with app_ui_follow_report(). A `hex` other than 0 is an aircraft
  // already known: there is nothing to search for, only to keep asking after.
  void (*follow_start)(const char* query, uint32_t hex);
  void (*follow_stop)();
  // Fetch the rain radar for these tiles, if it has changed since it was last
  // fetched. Answer with app_ui_set_rain(); no answer means no change.
  void (*request_rain)(const RainPlan& plan);
};

// Hands over rain that was fetched. The map's memory becomes the UI's.
void app_ui_set_rain(RainMap* map);

// The size of the photograph box on the detail screen.
// Opens the link back to the photograph that is showing, as a QR code to scan.
void app_ui_open_photo_link();
// Opens the details of the flight being followed, over its page.
void app_ui_follow_details();
// And back to the Follow page from them.
void app_ui_show_follow_page();

static constexpr int kPhotoBoxW = 376;
static constexpr int kPhotoBoxH = 196;

void app_ui_begin(lv_obj_t* screen, AircraftStore* store, Settings* settings, AlertEngine* alerts,
                  const AppHost* host);

// Every pass of the main loop.
void app_ui_tick(uint32_t now_ms);

// The name and the version over everything, for the first moments after
// start. Call once, after everything else on the screen has been built.
void app_ui_show_splash(const char* version);

// After each successful poll has been merged into the store.
void app_ui_on_poll(const AlertEvent& event, uint32_t now_ms);

void app_ui_set_lookup(uint32_t hex, const LookupInfo& info);
// Takes the pixels: the caller must not free or reuse them.
void app_ui_set_photo(uint32_t hex, const PhotoImage& image);
void app_ui_set_feed(const FeedStatus& status);
void app_ui_set_clock(int hour, int minute);   // -1 hides it (no time yet)

// After the settings sheet changed something.
void app_ui_settings_changed();

// Navigation, also used by the screenshot pass.
void app_ui_show_list();
void app_ui_select(uint32_t hex);
void app_ui_track(uint32_t hex);

// Finding and following one flight on the moving map.
void app_ui_open_search();
void app_ui_follow(const char* query);
void app_ui_follow_aircraft(uint32_t hex);   // one that is on the radar now   // as if it had been typed and "Find" tapped
void app_ui_follow_report(const FollowReport& report);
void app_ui_stop_following();
bool app_ui_following();
// What is on the screen and how the radar is set, in three short lines, for
// the record kept through a crash: the view, the filters, the map and feed.
void app_ui_describe(char* out, size_t size);
// For the simulator and the screenshot pass: a key of the search screen, and
// the scope's + and - buttons.
void app_ui_search_key(const char* key);
void app_ui_step_range(int direction);
void app_ui_follow_route_view(bool on);   // the whole route, or the aircraft in the middle
