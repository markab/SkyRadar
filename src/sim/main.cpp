// The desktop simulator: the panel's screens and logic in an SDL window.
//
//   skyradar-sim                      invented traffic round a sample home
//   skyradar-sim --emergency          ...with one aircraft squawking 7700
//   skyradar-sim --live LAT,LON       real traffic from adsb.fi (needs network)
//   skyradar-sim --shot DIR           write a BMP of each main-screen state, then exit
//   skyradar-sim --selftest           run the logic checks, no window
//
// Keys: + and - change the range, L list, Esc quits. The mouse is the finger.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <string>
#include <vector>

#include <curl/curl.h>
#include <lvgl.h>

#include "board_config.h"
#include "core/aircraft.h"
#include "core/alert_engine.h"
#include "core/feed_parse.h"
#include "core/mock_traffic.h"
#include "core/settings_model.h"
#include "sim/selftest.h"
#include "sim/sim_backend.h"
#include "ui/app_ui.h"

namespace {

AircraftStore s_store;
Settings s_settings;
AlertEngine s_alerts;
MockOptions s_mock;
bool s_live = false;
uint32_t s_clock_ms = 1000;       // the app's clock; --shot drives it by hand
uint32_t s_last_ok_ms = 0;

void host_lookup(uint32_t hex, const char* flight) {
  LookupInfo info;
  if (const MockLookup* found = mock_lookup(flight)) {
    info.state = LookupInfo::kReady;
    snprintf(info.operator_name, sizeof info.operator_name, "%s", found->operator_name);
    snprintf(info.type_name, sizeof info.type_name, "%s", found->type_name);
    snprintf(info.from_code, sizeof info.from_code, "%s", found->from_code);
    snprintf(info.from_name, sizeof info.from_name, "%s", found->from_name);
    snprintf(info.to_code, sizeof info.to_code, "%s", found->to_code);
    snprintf(info.to_name, sizeof info.to_name, "%s", found->to_name);
  } else {
    info.state = LookupInfo::kNotFound;
  }
  app_ui_set_lookup(hex, info);
}
void host_settings_changed() { s_alerts.reseed(); }
void host_open_settings() { printf("[sim] settings sheet requested (not built yet)\n"); }
void host_play_cue(uint8_t cue) { printf("[sim] sound cue 0x%02X\n", cue); }
void host_wake() { printf("[sim] wake the screen\n"); }
const AppHost kHost = {host_lookup, host_settings_changed, host_open_settings, host_play_cue, host_wake};

size_t curl_write(char* data, size_t size, size_t count, void* user) {
  static_cast<std::string*>(user)->append(data, size * count);
  return size * count;
}

bool fetch_live(std::vector<AircraftFix>* fixes) {
  char url[200];
  const int radius = static_cast<int>(s_settings.range_nm * 1.2 + 2);
  snprintf(url, sizeof url, "https://opendata.adsb.fi/api/v3/lat/%.4f/lon/%.4f/dist/%d",
           s_settings.home_lat, s_settings.home_lon, radius > 250 ? 250 : radius);
  std::string body;
  CURL* curl = curl_easy_init();
  if (!curl) return false;
  curl_easy_setopt(curl, CURLOPT_URL, url);
  curl_easy_setopt(curl, CURLOPT_USERAGENT, "SkyRadar-sim/" PUCK_FW_VERSION " (+https://github.com/markab/SkyRadar)");
  curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, curl_write);
  curl_easy_setopt(curl, CURLOPT_WRITEDATA, &body);
  curl_easy_setopt(curl, CURLOPT_TIMEOUT, 10L);
  curl_easy_setopt(curl, CURLOPT_ACCEPT_ENCODING, "");
  const CURLcode code = curl_easy_perform(curl);
  long status = 0;
  curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
  curl_easy_cleanup(curl);
  if (code != CURLE_OK || status != 200) {
    printf("[sim] feed failed: %s, HTTP %ld\n", curl_easy_strerror(code), status);
    return false;
  }
  const FeedParseResult result = feed_parse(body.data(), body.size(), fixes);
  printf("[sim] feed: %zu bytes, %d aircraft, %d with a position\n", body.size(), result.total, result.with_position);
  return result.ok;
}

void poll(double scenario_s) {
  std::vector<AircraftFix> fixes;
  bool ok = true;
  if (s_live) ok = fetch_live(&fixes);
  else mock_traffic({s_settings.home_lat, s_settings.home_lon}, scenario_s, s_mock, &fixes);
  if (!ok) return;
  s_store.apply(fixes, s_clock_ms);
  s_last_ok_ms = s_clock_ms;
  const AlertEvent event = s_alerts.evaluate(s_store.all(), s_settings, s_clock_ms);
  app_ui_on_poll(event, s_clock_ms);
  FeedStatus feed;
  feed.source = "adsb.fi";
  feed.last_ok_ms = s_last_ok_ms;
  app_ui_set_feed(feed);
}

void settle(int frames) {
  for (int i = 0; i < frames; ++i) {
    sim_backend_pump();
    app_ui_tick(s_clock_ms);
    lv_timer_handler();
    sim_backend_delay(5);
  }
  lv_refr_now(nullptr);
}

void shot(const char* dir, const char* name) {
  settle(30);
  char path[512];
  snprintf(path, sizeof path, "%s/%s.bmp", dir, name);
  if (sim_backend_save_bmp(path)) printf("[sim] wrote %s\n", path);
}

// Runs the invented scenario from `from_s` to `to_s` on the app's own clock,
// a poll every two seconds, without waiting for real time.
void run_scenario(double from_s, double to_s) {
  for (double t = from_s; t <= to_s; t += 2.0) {
    s_clock_ms = 1000 + static_cast<uint32_t>(t * 1000);
    poll(t);
    app_ui_tick(s_clock_ms);
  }
}

int shots(const char* dir) {
  app_ui_set_clock(14, 32);
  run_scenario(0, 40);
  shot(dir, "main");

  const uint32_t baw = 0x400A17, mil = 0x43C6F1;
  app_ui_select(baw);
  shot(dir, "detail");

  app_ui_track(baw);
  run_scenario(42, 200);
  shot(dir, "tracking");

  // The military transport crosses the 25 nm circle about four minutes in.
  app_ui_show_list();
  run_scenario(202, 330);
  shot(dir, "alert");
  app_ui_select(mil);
  shot(dir, "detail_military");

  app_ui_show_list();
  s_settings.range_nm = 250;
  app_ui_settings_changed();
  shot(dir, "main_250nm");
  s_settings.range_nm = 10;
  app_ui_settings_changed();
  shot(dir, "main_10nm");
  return 0;
}

}  // namespace

int main(int argc, char** argv) {
  const char* shot_dir = nullptr;
  // A sample home in southern England, used when none is given.
  s_settings.has_home = true;
  s_settings.home_lat = 51.28;
  s_settings.home_lon = -0.78;

  for (int i = 1; i < argc; ++i) {
    if (!strcmp(argv[i], "--selftest")) return selftest_run();
    else if (!strcmp(argv[i], "--emergency")) s_mock.emergency = true;
    else if (!strcmp(argv[i], "--shot") && i + 1 < argc) shot_dir = argv[++i];
    else if (!strcmp(argv[i], "--range") && i + 1 < argc) s_settings.range_nm = static_cast<uint16_t>(atoi(argv[++i]));
    else if (!strcmp(argv[i], "--live") && i + 1 < argc) {
      s_live = true;
      if (sscanf(argv[++i], "%lf,%lf", &s_settings.home_lat, &s_settings.home_lon) != 2) {
        fprintf(stderr, "--live wants LAT,LON\n");
        return 2;
      }
    } else {
      fprintf(stderr, "unknown option %s\n", argv[i]);
      return 2;
    }
  }

  lv_init();
  if (!sim_backend_begin()) return 1;
  curl_global_init(CURL_GLOBAL_DEFAULT);
  s_store.set_home({s_settings.home_lat, s_settings.home_lon});
  app_ui_begin(lv_scr_act(), &s_store, &s_settings, &s_alerts, &kHost);

  if (shot_dir) {
    const int code = shots(shot_dir);
    sim_backend_end();
    return code;
  }

  const uint32_t start = lv_tick_get();
  uint32_t last_poll = 0;
  bool polled = false;
  while (sim_backend_pump()) {
    s_clock_ms = 1000 + lv_tick_elaps(start);
    const uint32_t every = s_live ? s_settings.poll_s * 1000u : 2000u;
    if (!polled || s_clock_ms - last_poll >= every) {
      polled = true;
      last_poll = s_clock_ms;
      poll((s_clock_ms - 1000) / 1000.0);
    }
    const time_t now = time(nullptr);
    const struct tm* local = localtime(&now);
    app_ui_set_clock(local->tm_hour, local->tm_min);

    switch (sim_backend_take_key()) {
      case 'l': app_ui_show_list(); break;
      case '=': case '+':
        for (int i = 0; i + 1 < kRangeStepCount; ++i)
          if (kRangeSteps[i] == s_settings.range_nm) { s_settings.range_nm = kRangeSteps[i + 1]; break; }
        app_ui_settings_changed();
        break;
      case '-':
        for (int i = 1; i < kRangeStepCount; ++i)
          if (kRangeSteps[i] == s_settings.range_nm) { s_settings.range_nm = kRangeSteps[i - 1]; break; }
        app_ui_settings_changed();
        break;
      default: break;
    }
    app_ui_tick(s_clock_ms);
    lv_timer_handler();
    sim_backend_delay(5);
  }
  sim_backend_end();
  return 0;
}
