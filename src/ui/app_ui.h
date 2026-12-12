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
#include "core/settings_model.h"

struct LookupInfo {
  enum State : uint8_t { kNone, kLoading, kReady, kNotFound } state = kNone;
  char operator_name[40] = "";
  char type_name[44] = "";
  char from_code[5] = "", from_name[28] = "";
  char to_code[5] = "", to_name[28] = "";
};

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
};

void app_ui_begin(lv_obj_t* screen, AircraftStore* store, Settings* settings, AlertEngine* alerts,
                  const AppHost* host);

// Every pass of the main loop.
void app_ui_tick(uint32_t now_ms);

// After each successful poll has been merged into the store.
void app_ui_on_poll(const AlertEvent& event, uint32_t now_ms);

void app_ui_set_lookup(uint32_t hex, const LookupInfo& info);
void app_ui_set_feed(const FeedStatus& status);
void app_ui_set_clock(int hour, int minute);   // -1 hides it (no time yet)

// After the settings sheet changed something.
void app_ui_settings_changed();

// Navigation, also used by the screenshot pass.
void app_ui_show_list();
void app_ui_select(uint32_t hex);
void app_ui_track(uint32_t hex);
