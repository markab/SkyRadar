// The desktop simulator: the panel's screens and logic in an SDL window.
//
//   skyradar-sim                      invented traffic round a sample home
//   skyradar-sim --emergency          ...with one aircraft squawking 7700
//   skyradar-sim --live LAT,LON       real traffic from adsb.fi (needs network)
//   skyradar-sim --shot DIR           write a BMP of each main-screen state, then exit
//   skyradar-sim --selftest           run the logic checks, no window
//
// Keys: + and - change the range, L list, S settings, Esc quits. The mouse is
// the finger, and the keyboard types into the sheet when it asks for text.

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
#include "core/feed_plan.h"
#include "core/mock_traffic.h"
#include "core/settings_model.h"
#include "sim/selftest.h"
#include "sim/sim_backend.h"
#include "ui/app_ui.h"
#include "ui_panel/settings_sheet.h"
#include "ui_panel/sheet_bridge.h"

namespace {

AircraftStore s_store;
Settings s_settings;
AlertEngine s_alerts;
MockOptions s_mock;
bool s_live = false;
uint32_t s_clock_ms = 1000;       // the app's clock; --shot drives it by hand
uint32_t s_last_ok_ms = 0;
const char* s_feed_name = "adsb.fi";

bool http_get(const char* url, std::string* body, long* status);

// Where the one followable mock flight is going: New York, or for trying the
// whole-route view, Sydney and Edinburgh.
int s_mock_route = 0;
const geo::LatLon kMockEnds[] = {{40.6398, -73.7789}, {-33.9461, 151.1772}, {55.9500, -3.3725}};
const char* const kMockEndCode[] = {"JFK", "SYD", "EDI"};
const char* const kMockEndName[] = {"New York", "Sydney", "Edinburgh"};

void host_lookup(uint32_t hex, const char* flight) {
  if (s_live) {
    // The real thing, as the panel asks it: the airframe, then the callsign alone.
    LookupInfo info;
    info.state = LookupInfo::kNotFound;
    char url[120];
    std::string body;
    long status = 0;
    lookup_url_aircraft(hex, flight, url, sizeof url);
    if (http_get(url, &body, &status) && status == 200) info = lookup_parse(body.data(), body.size());
    else if (status == 404 && lookup_url_callsign(flight, url, sizeof url) && http_get(url, &body, &status) && status == 200)
      info = lookup_parse(body.data(), body.size());
    printf("[sim] lookup %06x %s: %s\n", hex, flight, info.state == LookupInfo::kReady ? "found" : "nothing known");
    app_ui_set_lookup(hex, info);
    return;
  }
  LookupInfo info;
  if (const MockLookup* found = mock_lookup(flight)) {
    info.state = LookupInfo::kReady;
    snprintf(info.operator_name, sizeof info.operator_name, "%s", found->operator_name);
    snprintf(info.type_name, sizeof info.type_name, "%s", found->type_name);
    snprintf(info.from_code, sizeof info.from_code, "%s", found->from_code);
    snprintf(info.from_name, sizeof info.from_name, "%s", found->from_name);
    snprintf(info.to_code, sizeof info.to_code, "%s", found->to_code);
    snprintf(info.to_name, sizeof info.to_name, "%s", found->to_name);
    if (!strcmp(found->from_code, "LHR") && !strcmp(found->to_code, "JFK")) {
      // The one mock flight that can be followed needs its airports placed.
      info.has_from = info.has_to = true;
      info.from_lat = 51.4706f; info.from_lon = -0.46194f;
      info.to_lat = 40.6398f; info.to_lon = -73.7789f;
      if (s_mock_route) {
        // Other ends for the same flight, to try the map on: far and near.
        info.to_lat = static_cast<float>(kMockEnds[s_mock_route].lat);
        info.to_lon = static_cast<float>(kMockEnds[s_mock_route].lon);
        snprintf(info.to_code, sizeof info.to_code, "%s", kMockEndCode[s_mock_route]);
        snprintf(info.to_name, sizeof info.to_name, "%s", kMockEndName[s_mock_route]);
      }
    }
  } else {
    info.state = LookupInfo::kNotFound;
  }
  app_ui_set_lookup(hex, info);
}
// The radar's own controls (the range buttons) changed a setting.
// The photograph, as the panel fetches it: ask which, fetch it, decode it.
void host_photo(uint32_t hex) {
  PhotoImage image;
  if (s_live) {
    char url[160];
    std::string body;
    long status = 0;
    photo_api_url(hex, url, sizeof url);
    if (http_get(url, &body, &status) && status == 200) {
      const PhotoRef ref = photo_parse(body.data(), body.size());
      if (ref.found && http_get(ref.url, &body, &status) && status == 200 &&
          photo_decode(reinterpret_cast<const uint8_t*>(body.data()), body.size(), kPhotoBoxW, kPhotoBoxH, &image))
        photo_credit(ref, image.credit, sizeof image.credit), snprintf(image.link, sizeof(image.link), "%s", ref.link);
      printf("[sim] photo %06x: %s\n", hex, image.pixels ? image.credit : "none");
    }
  } else {
    // Invented traffic has no photographs: a recorded one stands in for one aircraft.
    std::string jpeg;
    FILE* f = hex == 0x400A17 ? fopen("test/fixtures/photo_sample.jpg", "rb") : nullptr;
    if (f) {
      char buf[8192];
      size_t n;
      while ((n = fread(buf, 1, sizeof buf, f)) > 0) jpeg.append(buf, n);
      fclose(f);
      if (photo_decode(reinterpret_cast<const uint8_t*>(jpeg.data()), jpeg.size(), kPhotoBoxW, kPhotoBoxH, &image))
        snprintf(image.credit, sizeof image.credit, "\xC2\xA9 Sample Photographer \xC2\xB7 planespotters.net");
        snprintf(image.link, sizeof image.link, "https://www.planespotters.net/photo/1993218/d-aijb-lufthansa-city-airbus-a320-271n");
    }
  }
  app_ui_set_photo(hex, image);
}

void host_settings_changed() {
  s_alerts.reseed();
  sheet_bridge_push();
}
void host_open_settings() { settings_sheet_open(settings_sheet_page(), true); }
void host_play_cue(uint8_t cue) { printf("[sim] sound cue 0x%02X\n", cue); }
void host_wake() { printf("[sim] wake the screen\n"); }
// ---- following one flight
// Live, the feeds are asked as the panel asks them. Otherwise one flight is
// invented: BAW117 (or BA117, or G-VIIX), a third of the way to New York.
struct SimFollow {
  bool on = false;
  bool searching = false;
  char query[12] = "";
  uint32_t hex = 0;
  uint32_t start_ms = 0;
  uint32_t next_ms = 0;
  int lose_after_s = -1;   // the mock flight goes quiet this long after it is found
  bool local = false;      // taken over from the radar: the mock sky goes on supplying it
} s_fol;

class CurlFetcher : public Fetcher {
 public:
  int get(const char* url, const char** body, size_t* length) override {
    long status = 0;
    // The feeds allow a request a second.
    sim_backend_delay(1100);
    if (!http_get(url, &body_, &status)) return 0;
    *body = body_.data();
    *length = body_.size();
    printf("[sim] follow: %s -> HTTP %ld, %zu bytes\n", url, status, body_.size());
    return static_cast<int>(status);
  }
 private:
  std::string body_;
};

AircraftFix mock_follow_fix(uint32_t since_ms) {
  const geo::LatLon lhr{51.4706, -0.46194}, jfk = kMockEnds[s_mock_route];
  const double total = geo::distance_nm(lhr, jfk);
  const double flown = total * 0.31 + 478.0 * (since_ms / 3600000.0);
  const geo::LatLon at = geo::destination(lhr, geo::bearing_deg(lhr, jfk), flown);
  AircraftFix fix;
  fix.hex = 0x400A17 + static_cast<uint32_t>(s_mock_route);
  snprintf(fix.flight, sizeof fix.flight, "BAW117");
  snprintf(fix.reg, sizeof fix.reg, "G-VIIX");
  snprintf(fix.type, sizeof fix.type, "B772");
  fix.lat = at.lat;
  fix.lon = at.lon;
  fix.has_pos = true;
  fix.alt_ft = 38000;
  fix.gs = 478;
  fix.track = static_cast<float>(geo::bearing_deg(at, jfk));
  fix.squawk = 2241;
  return fix;
}

void host_follow_start(const char* query, uint32_t hex) {
  s_fol.on = true;
  s_fol.searching = hex == 0;
  s_fol.hex = hex;
  s_fol.local = hex != 0;
  s_fol.start_ms = s_clock_ms;
  s_fol.next_ms = s_clock_ms + 2000;
  snprintf(s_fol.query, sizeof s_fol.query, "%s", query);
}
void host_follow_stop() { s_fol.on = false; }

// One step of following: the search, then a look every few seconds.
void follow_step() {
  FollowReport report;
  if (s_fol.searching) {
    s_fol.searching = false;
    SearchResult result = SearchResult::NotFound;
    if (s_live) {
      CurlFetcher fetcher;
      result = flight_search(s_fol.query, FeedProvider::AdsbFi, fetcher, &report.fix);
    } else if (!strcmp(s_fol.query, "BAW117") || !strcmp(s_fol.query, "BA117") || !strcmp(s_fol.query, "G-VIIX")) {
      report.fix = mock_follow_fix(0);
      result = SearchResult::Found;
    }
    report.kind = result == SearchResult::Found ? FollowReport::Found
                  : result == SearchResult::Failed ? FollowReport::Failed : FollowReport::NotFound;
    printf("[sim] follow %s: %s\n", s_fol.query, result == SearchResult::Found ? report.fix.flight : "not found");
    if (result == SearchResult::Found) {
      s_fol.hex = report.fix.hex;
      s_fol.start_ms = s_clock_ms;
      s_fol.next_ms = s_clock_ms + 5000;
    } else {
      s_fol.on = false;
    }
    app_ui_follow_report(report);
    return;
  }
  if (s_fol.hex == 0 || static_cast<int32_t>(s_clock_ms - s_fol.next_ms) < 0) return;
  s_fol.next_ms = s_clock_ms + 5000;
  SearchResult result;
  if (s_live) {
    CurlFetcher fetcher;
    result = flight_refresh(s_fol.hex, FeedProvider::AdsbFi, fetcher, &report.fix);
  } else {
    const uint32_t since = s_clock_ms - s_fol.start_ms;
    const bool quiet = s_fol.lose_after_s >= 0 && since > static_cast<uint32_t>(s_fol.lose_after_s) * 1000u;
    result = quiet ? SearchResult::NotFound : SearchResult::Found;
    if (s_fol.local) {
      // One of the mock sky's own: ask the mock sky where it has got to.
      std::vector<AircraftFix> fixes;
      mock_traffic({s_settings.home_lat, s_settings.home_lon}, (s_clock_ms - 1000) / 1000.0, s_mock, &fixes);
      result = SearchResult::NotFound;
      for (const AircraftFix& fix : fixes) {
        if (fix.hex == s_fol.hex) { report.fix = fix; result = SearchResult::Found; }
      }
    } else {
      report.fix = mock_follow_fix(since);
    }
  }
  if (result == SearchResult::Failed) return;
  report.kind = result == SearchResult::Found ? FollowReport::Fix : FollowReport::Missed;
  app_ui_follow_report(report);
}

// Rain, as the panel fetches it: the index, then each tile. Invented traffic
// gets invented rain, the same every time, so the pictures do not change.
uint32_t s_rain_time = 0;
RainPlan s_rain_plan;
void host_rain(const RainPlan& plan) {
  RainMap map;
  if (s_live) {
    std::string body;
    long status = 0;
    if (!http_get(kRainIndexUrl, &body, &status) || status != 200) return;
    const RainFrame frame = rain_parse_index(body.data(), body.size());
    if (!frame.found || (frame.time == s_rain_time && plan == s_rain_plan)) return;
    if (!rain_map_begin(&map, plan)) return;
    int read = 0;
    for (int iy = 0; iy < plan.ny; ++iy) {
      for (int ix = 0; ix < plan.nx; ++ix) {
        char url[200];
        rain_tile_url(frame, plan, ix, iy, url, sizeof url);
        if (http_get(url, &body, &status) && status == 200 &&
            rain_map_add(&map, ix, iy, reinterpret_cast<const uint8_t*>(body.data()), body.size()))
          ++read;
      }
    }
    map.time = frame.time;
    const time_t now = time(nullptr);
    map.age_s = now > static_cast<time_t>(frame.time) ? static_cast<uint32_t>(now - frame.time) : 0;
    s_rain_time = frame.time;
    s_rain_plan = plan;
    printf("[sim] rain: zoom %d, %d of %d tiles, %u s old\n", plan.zoom, read, plan.nx * plan.ny, map.age_s);
  } else {
    if (s_rain_time != 0 && plan == s_rain_plan) return;
    if (!rain_map_begin(&map, plan)) return;
    // A front west of the sample home with showers behind it, from a few waves.
    const int w = plan.nx * kRainTile, h = plan.ny * kRainTile;
    const double scale = static_cast<double>(1 << plan.zoom) * kRainTile;
    for (int y = 0; y < h; ++y) {
      for (int x = 0; x < w; ++x) {
        const double gx = (plan.x0 * kRainTile + x) / scale * 4096, gy = (plan.y0 * kRainTile + y) / scale * 4096;
        const double front = exp(-pow(((gx - 2032) * 0.8 + (gy - 1361) * 0.6) / 3.5, 2)) * 1.5;
        const double lumps = sin(gx * 0.9) * cos(gy * 1.1) * 0.5 + sin(gx * 2.3 + gy * 1.7) * 0.3 + sin(gx * 5.1 - gy * 4.3) * 0.2;
        const double v = front + lumps * 0.8 - 0.75;
        map.levels[y * w + x] = v < 0 ? 0 : v < 0.25 ? 1 : v < 0.5 ? 2 : v < 0.8 ? 3 : 4;
      }
    }
    map.age_s = 6 * 60;
    s_rain_time = 1;
    s_rain_plan = plan;
  }
  app_ui_set_rain(&map);
}

const AppHost kHost = {host_lookup,   host_settings_changed, host_open_settings, host_play_cue,
                       host_wake,     host_photo,            host_follow_start,  host_follow_stop,
                       host_rain};

// ------------------------------------------------------- the settings sheet ---
// The sheet is the panel's own. Here its device half is invented: a WiFi
// network that is always there, a scan that finds four, a join that works.

SheetWifi s_wifi;
uint32_t s_scan_done_ms = 0;
uint32_t s_join_done_ms = 0;
char s_joining[33] = {};
uint32_t s_failures = 0;

void sheet_settings_changed() {
  s_store.set_home({s_settings.home_lat, s_settings.home_lon});
  s_alerts.reseed();
  app_ui_settings_changed();
}

void sheet_start_scan() {
  SheetScan scan;
  scan.running = true;
  settings_sheet_set_scan(scan);
  s_scan_done_ms = lv_tick_get() + 1200;
}

void sheet_join(const char* ssid, const char* /*password*/) {
  snprintf(s_joining, sizeof s_joining, "%s", ssid);
  s_join_done_ms = lv_tick_get() + 1500;
}

void sheet_forget(const char* ssid) {
  for (int i = 0; i < s_wifi.saved_count; ++i) {
    if (!strcmp(s_wifi.saved[i].ssid, ssid)) {
      for (int j = i; j + 1 < s_wifi.saved_count; ++j) s_wifi.saved[j] = s_wifi.saved[j + 1];
      --s_wifi.saved_count;
      break;
    }
  }
  if (!strcmp(s_wifi.ssid, ssid)) s_wifi.connected = false;
  settings_sheet_set_wifi(s_wifi);
}

bool sheet_set_name(const char* name, char* error, size_t error_size) {
  if (strlen(name) < 2 || strlen(name) >= sizeof s_settings.hostname) {
    snprintf(error, error_size, "Between 2 and 31 letters, digits or dashes");
    return false;
  }
  snprintf(s_settings.hostname, sizeof s_settings.hostname, "%s", name);
  return true;
}

void push_device() {
  SheetDevice device;
  snprintf(device.firmware, sizeof device.firmware, "%s", PUCK_FW_VERSION);
  snprintf(device.host, sizeof device.host, "%s", s_settings.hostname);
  snprintf(device.ip, sizeof device.ip, "%s", s_wifi.connected ? "192.168.1.84" : "");
  snprintf(device.mac, sizeof device.mac, "30:ED:A0:12:34:56");
  device.uptime_s = s_clock_ms / 1000;
  device.internal_free = 212 * 1024;
  device.internal_largest = 96 * 1024;
  device.psram_free = 27u * 1024 * 1024;
  device.psram_total = 32u * 1024 * 1024;
  device.rssi = s_wifi.rssi;
  device.wifi_connected = s_wifi.connected;
  device.ever_read = s_last_ok_ms != 0;
  device.last_read_age_s = (s_clock_ms - s_last_ok_ms) / 1000;
  device.failures_in_a_row = s_failures;
  snprintf(device.feed_name, sizeof device.feed_name, "adsb.fi");
  snprintf(device.memory, sizeof device.memory,
           "Largest block fell to 41 KB at 0 h 3 min, during a reading.\n"
           "Kept, in KB: readings 1, follow 0, lookups 0,\n"
           "photographs 0, rain 0, update checks 0.");
  device.auto_check = s_settings.updates_auto;
  settings_sheet_set_device(device);
}

void sheet_begin(bool with_wifi) {
  SheetActions actions;
  SheetBridgeHost bridge;
  bridge.settings_changed = sheet_settings_changed;
  bridge.preview_brightness = [](uint8_t level) { printf("[sim] backlight %u\n", level); };
  bridge.play_cue = host_play_cue;
  sheet_bridge_begin(&s_settings, bridge, &actions);
  actions.start_scan = sheet_start_scan;
  actions.join_network = sheet_join;
  actions.forget_network = sheet_forget;
  actions.set_device_name = sheet_set_name;
  actions.set_auto_check = [](bool on) { s_settings.updates_auto = on; };
  actions.check_update = [] { printf("[sim] check for an update\n"); };
  actions.install_update = [] { printf("[sim] install the update\n"); };
  actions.restart = [] { printf("[sim] restart\n"); };
  settings_sheet_create(lv_scr_act(), actions);
  sheet_bridge_push();

  if (with_wifi) {
    s_wifi.connected = true;
    snprintf(s_wifi.ssid, sizeof s_wifi.ssid, "Home WiFi");
    s_wifi.rssi = -58;
    s_wifi.channel = 6;
    snprintf(s_wifi.ip, sizeof s_wifi.ip, "192.168.1.84");
    s_wifi.saved_count = 1;
    snprintf(s_wifi.saved[0].ssid, sizeof s_wifi.saved[0].ssid, "Home WiFi");
    s_wifi.saved[0].rssi = -58;
    s_wifi.saved[0].in_range = true;
  }
  settings_sheet_set_wifi(s_wifi);
  SheetPresence presence;
  presence.connected = true;
  presence.present = true;
  presence.has_distance = true;
  presence.distance_cm = 140;
  settings_sheet_set_presence(presence);
  SheetCrash crash;
  crash.restart = SheetRestart::PowerOn;
  settings_sheet_set_crash(crash);
  push_device();
}

// The invented scan and join finishing, and the Device page's figures.
void sheet_tick() {
  const uint32_t now = lv_tick_get();
  if (s_scan_done_ms != 0 && now >= s_scan_done_ms) {
    s_scan_done_ms = 0;
    SheetScan scan;
    const char* names[] = {"Home WiFi", "Home WiFi Guest", "BT-Hub-7TQ2", "Coffee Shop"};
    const int8_t rssi[] = {-52, -61, -74, -83};
    scan.count = 4;
    for (int i = 0; i < 4; ++i) {
      snprintf(scan.results[i].ssid, sizeof scan.results[i].ssid, "%s", names[i]);
      scan.results[i].rssi = rssi[i];
      scan.results[i].secure = i != 3;
    }
    settings_sheet_set_scan(scan);
  }
  if (s_join_done_ms != 0 && now >= s_join_done_ms) {
    s_join_done_ms = 0;
    s_wifi.connected = true;
    snprintf(s_wifi.ssid, sizeof s_wifi.ssid, "%s", s_joining);
    s_wifi.rssi = -55;
    s_wifi.channel = 6;
    snprintf(s_wifi.ip, sizeof s_wifi.ip, "192.168.1.84");
    bool saved = false;
    for (int i = 0; i < s_wifi.saved_count; ++i) saved |= !strcmp(s_wifi.saved[i].ssid, s_joining);
    if (!saved && s_wifi.saved_count < SHEET_MAX_NETWORKS) {
      SheetNetwork& slot = s_wifi.saved[s_wifi.saved_count++];
      snprintf(slot.ssid, sizeof slot.ssid, "%s", s_joining);
      slot.rssi = -55;
      slot.in_range = true;
    }
    settings_sheet_set_wifi(s_wifi);
    SheetJoinStatus join;
    join.state = SheetJoin::Joined;
    settings_sheet_set_join(join);
  }
  static uint32_t last_device = 0;
  if (now - last_device >= 1000) {
    last_device = now;
    push_device();
  }
}

size_t curl_write(char* data, size_t size, size_t count, void* user) {
  static_cast<std::string*>(user)->append(data, size * count);
  return size * count;
}

// GET an address. True when there was an answer of any kind; `*status` is its code.
bool http_get(const char* url, std::string* body, long* status) {
  body->clear();
  *status = 0;
  CURL* curl = curl_easy_init();
  if (!curl) return false;
  curl_easy_setopt(curl, CURLOPT_URL, url);
  curl_easy_setopt(curl, CURLOPT_USERAGENT, "SkyRadar-sim/" PUCK_FW_VERSION " (+https://github.com/markab/SkyRadar)");
  curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, curl_write);
  curl_easy_setopt(curl, CURLOPT_WRITEDATA, body);
  curl_easy_setopt(curl, CURLOPT_TIMEOUT, 10L);
  curl_easy_setopt(curl, CURLOPT_ACCEPT_ENCODING, "");
  const CURLcode code = curl_easy_perform(curl);
  curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, status);
  curl_easy_cleanup(curl);
  if (code != CURLE_OK) printf("[sim] %s: %s\n", url, curl_easy_strerror(code));
  return code == CURLE_OK;
}

bool fetch_live(std::vector<AircraftFix>* fixes) {
  char url[200];
  const bool local = s_settings.feed == FeedChoice::Local && s_settings.local_host[0] != '\0';
  if (local) feed_local_url(s_settings.local_host, url, sizeof url);
  else feed_url(FeedProvider::AdsbFi, s_settings.home_lat, s_settings.home_lon, feed_radius_nm(s_settings), url,
                sizeof url);
  std::string body;
  long status = 0;
  if (!http_get(url, &body, &status) || status != 200) {
    printf("[sim] feed failed: HTTP %ld\n", status);
    return false;
  }
  const FeedParseResult result = feed_parse(body.data(), body.size(), fixes);
  if (local) feed_trim(fixes, {s_settings.home_lat, s_settings.home_lon}, feed_radius_nm(s_settings));
  s_feed_name = local ? "local" : "adsb.fi";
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
  feed.source = s_feed_name;
  feed.last_ok_ms = s_last_ok_ms;
  app_ui_set_feed(feed);
}

void settle(int frames) {
  for (int i = 0; i < frames; ++i) {
    sim_backend_pump();
    sheet_tick();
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
  // A picture cannot show what takes a touch. On the pages that show the
  // range buttons, a finger on each must reach a 44 px button and not the
  // page that lies around it.
  // The Route button, between two others at the foot of the Follow page.
  if (!strcmp(name, "follow")) {
    lv_point_t at{851, 544};
    lv_obj_t* hit = lv_indev_search_obj(lv_scr_act(), &at);
    if (!hit || lv_obj_get_width(hit) != 104) printf("[sim] TAP FAILS: follow, Route button\n");
  }
  for (const char* page : {"main", "detail", "tracking", "follow"}) {
    if (strcmp(name, page)) continue;
    for (lv_coord_t x : {646, 794}) {
      lv_point_t at{x, 34};
      lv_obj_t* hit = lv_indev_search_obj(lv_scr_act(), &at);
      if (!hit || lv_obj_get_width(hit) != 44) printf("[sim] TAP FAILS: %s, range button at %d\n", name, x);
    }
  }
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
  // What the panel shows first.
  app_ui_show_splash(PUCK_FW_VERSION);
  settle(3);
  shot(dir, "splash");
  s_clock_ms += 3000;
  settle(3);
  // Military alerts are on only for the two pictures that are about them, so
  // the rest show the radar as it usually looks.
  s_settings.al_mil = false;
  app_ui_settings_changed();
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
  run_scenario(202, 300);
  s_settings.al_mil = true;
  app_ui_settings_changed();
  run_scenario(300, 330);
  shot(dir, "alert");
  app_ui_select(mil);
  shot(dir, "detail_military");

  s_settings.al_mil = false;
  app_ui_settings_changed();
  run_scenario(330, 334);

  // "Most aircraft" at work: the nearest five, and the header saying so.
  app_ui_show_list();
  s_settings.max_ac = 5;
  app_ui_settings_changed();
  settle(3);
  shot(dir, "main_nearest_5");
  s_settings.max_ac = 200;
  app_ui_settings_changed();

  // An emergency squawk: no banner, the code on its row at the head of the list.
  app_ui_show_list();
  s_mock.emergency = true;
  run_scenario(334, 336);
  shot(dir, "alert_emergency");
  s_mock.emergency = false;
  run_scenario(336, 338);
  // The banner is for the panel's own troubles, and takes the handle's place.
  {
    FeedStatus feed;
    feed.source = s_feed_name;
    feed.last_ok_ms = s_last_ok_ms;
    feed.wifi = false;
    app_ui_set_feed(feed);
    s_clock_ms += 1000;
    settle(3);
    shot(dir, "no_wifi");
    feed.wifi = true;
    // Both public feeds silent: the panel's own connection, most likely.
    feed.problem = true;
    feed_trouble(FeedProvider::AdsbLol, 1u << 0, "no answer", false, feed.message, sizeof feed.message);
    app_ui_set_feed(feed);
    s_clock_ms += 1000;
    settle(3);
    shot(dir, "feed_trouble");
    feed.problem = false;
    app_ui_set_feed(feed);
  }

  app_ui_show_list();
  s_settings.range_nm = 250;
  app_ui_settings_changed();
  shot(dir, "main_250nm");
  // The same with the land and the sea in colour, close in and far out.
  // (The moving map, which goes much wider, is in follow_details_colour.)
  s_settings.map_fill = true;
  for (uint16_t nm : {10, 50, 250}) {
    char name[32];
    snprintf(name, sizeof name, "main_colour_%u", nm);
    s_settings.range_nm = nm;
    app_ui_settings_changed();
    settle(3);
    shot(dir, name);
  }
  // Rain over it, and over the plain map.
  s_settings.show_rain = true;
  for (uint16_t nm : {10, 50, 250}) {
    char name[32];
    snprintf(name, sizeof name, "main_rain_%u", nm);
    s_settings.range_nm = nm;
    app_ui_settings_changed();
    s_clock_ms += 300;
    settle(5);
    shot(dir, name);
  }
  s_settings.map_fill = false;
  s_clock_ms += 300;
  app_ui_settings_changed();
  settle(5);
  shot(dir, "main_rain_lines");
  s_settings.show_rain = false;
  s_settings.map_fill = false;
  s_settings.show_bases = true;
  s_settings.range_nm = 100;
  app_ui_settings_changed();
  settle(3);
  shot(dir, "main_bases");
  s_settings.range_nm = 50;
  app_ui_settings_changed();
  settle(3);
  shot(dir, "main_bases_50nm");
  s_settings.show_bases = false;

  // The same sky with an outline for each kind of aircraft.
  s_settings.range_nm = 50;
  s_settings.symbols_by_type = true;
  s_settings.label_line = LabelLine::Type;
  app_ui_settings_changed();
  settle(3);
  shot(dir, "main_symbols");
  // As a fresh panel draws it: symbols by type on the coloured map.
  s_settings.label_line = LabelLine::Level;
  s_settings.map_fill = true;
  app_ui_settings_changed();
  settle(3);
  shot(dir, "main_fresh");
  // Military first in the list: RRR4521 leads, nearer aircraft below it.
  s_settings.mil_first = true;
  app_ui_settings_changed();
  settle(3);
  shot(dir, "main_mil_first");
  s_settings.mil_first = false;
  app_ui_settings_changed();
  settle(3);
  // The places list, dropped from the button at the top left of the scope.
  {
    lv_point_t at{38, 38};
    lv_obj_t* hit = lv_indev_search_obj(lv_scr_act(), &at);
    if (!hit || lv_obj_get_width(hit) != 44) printf("[sim] TAP FAILS: main, places button\n");
    else lv_event_send(hit, LV_EVENT_CLICKED, nullptr);
    settle(2);
    shot(dir, "main_places");
    lv_point_t row{100, 94};
    lv_obj_t* item = lv_indev_search_obj(lv_layer_top(), &row);
    if (!item || lv_obj_get_width(item) != 220) printf("[sim] TAP FAILS: main, first place in the list\n");
    lv_point_t away{500, 300};
    lv_obj_t* glass = lv_indev_search_obj(lv_layer_top(), &away);
    if (glass) lv_event_send(glass, LV_EVENT_CLICKED, nullptr);
    else printf("[sim] TAP FAILS: main, nothing closes the places list\n");
    settle(2);
    if (lv_indev_search_obj(lv_layer_top(), &away)) printf("[sim] TAP FAILS: main, the places list stays open\n");
    // Picking the second place moves to it and closes the list.
    lv_obj_t* button = lv_indev_search_obj(lv_scr_act(), &at);
    if (button) lv_event_send(button, LV_EVENT_CLICKED, nullptr);
    settle(2);
    lv_point_t second{100, 146};
    lv_obj_t* caravan = lv_indev_search_obj(lv_layer_top(), &second);
    if (caravan) lv_event_send(caravan, LV_EVENT_CLICKED, nullptr);
    settle(2);
    if (s_settings.place != 1 || s_settings.home_lat != s_settings.places[1].lat ||
        lv_indev_search_obj(lv_layer_top(), &away))
      printf("[sim] TAP FAILS: main, picking a place from the list\n");
    places_store(s_settings);
    s_settings.place = 0;
    places_apply(s_settings);
    app_ui_settings_changed();
    settle(2);
  }
  s_settings.map_fill = false;
  s_settings.symbols_by_type = false;
  s_settings.range_nm = 250;
  app_ui_settings_changed();

  // Follow, from an aircraft that is open on the radar.
  s_settings.range_nm = 50;
  app_ui_settings_changed();
  app_ui_select(baw);
  settle(3);
  shot(dir, "detail_buttons");
  app_ui_open_photo_link();
  shot(dir, "detail_photo_link");
  app_ui_follow_aircraft(baw);
  settle(5);
  shot(dir, "follow_from_radar");
  app_ui_stop_following();
  s_settings.range_nm = 250;
  app_ui_settings_changed();

  // Finding a flight and following it across the Atlantic.
  app_ui_open_search();
  for (const char* key : {"B", "A", "1", "1", "7"}) app_ui_search_key(key);
  settle(3);
  shot(dir, "follow_search");
  app_ui_follow("BA117");
  settle(3);
  follow_step();
  for (int i = 0; i < 20; ++i) {   // a quarter of an hour of fixes
    s_clock_ms += 45000;
    s_fol.next_ms = s_clock_ms;
    settle(1);
    follow_step();
  }
  settle(5);
  shot(dir, "follow");
  // The whole route, held still, the aircraft part of the way along it.
  app_ui_follow_route_view(true);
  settle(5);
  shot(dir, "follow_route");
  s_settings.map_fill = true;
  app_ui_settings_changed();
  settle(5);
  shot(dir, "follow_route_colour");
  s_settings.map_fill = false;
  app_ui_settings_changed();
  app_ui_follow_route_view(false);
  settle(3);
  // Its details, opened from the Follow page, and back again.
  app_ui_follow_details();
  settle(5);
  shot(dir, "follow_details");
  s_settings.map_fill = true;
  app_ui_settings_changed();
  settle(3);
  shot(dir, "follow_details_colour");
  s_settings.map_fill = false;
  app_ui_settings_changed();
  app_ui_show_follow_page();
  settle(3);
  for (int i = 0; i < 3; ++i) app_ui_step_range(1);
  settle(5);
  shot(dir, "follow_wide");
  // Out of reach of the receivers for an hour and a half.
  s_clock_ms += 90 * 60 * 1000;
  settle(5);
  shot(dir, "follow_estimated");
  app_ui_step_range(-1);
  app_ui_step_range(-1);
  settle(5);
  shot(dir, "follow_estimated_near");
  // The same on a very long route and a very short one.
  for (int route = 1; route <= 2; ++route) {
    app_ui_stop_following();
    s_mock_route = route;
    app_ui_follow("BA117");
    settle(3);
    follow_step();
    for (int i = 0; i < 6; ++i) {
      s_clock_ms += 45000;
      s_fol.next_ms = s_clock_ms;
      settle(1);
      follow_step();
    }
    settle(5);
    shot(dir, route == 1 ? "follow_long" : "follow_short");
    app_ui_follow_route_view(true);
    settle(5);
    shot(dir, route == 1 ? "follow_route_long" : "follow_route_short");
    s_settings.map_fill = true;
    app_ui_settings_changed();
    settle(5);
    shot(dir, route == 1 ? "follow_route_long_colour" : "follow_route_short_colour");
    s_settings.map_fill = false;
    app_ui_settings_changed();
  }
  s_mock_route = 0;
  app_ui_follow("XX999");
  settle(3);
  follow_step();
  settle(3);
  shot(dir, "follow_not_found");
  app_ui_stop_following();
  s_settings.range_nm = 10;
  app_ui_settings_changed();
  run_scenario(334, 338);  // a fresh reading: the clock moved on while a flight was followed
  shot(dir, "main_10nm");
  s_settings.range_nm = 50;
  app_ui_settings_changed();
  s_settings.al_mil = true;
  // The settings pages show what a fresh panel starts with, not the scope
  // arranged for the pictures above.
  {
    const Settings fresh;
    s_settings.range_nm = fresh.range_nm;
    s_settings.symbols_by_type = fresh.symbols_by_type;
    s_settings.show_ground = fresh.show_ground;
    s_settings.map_fill = fresh.map_fill;
  }
  sheet_bridge_push();

  // The settings sheet, a page at a time, then the screens that lie over it.
  static const char* const PAGES[] = {"display", "sound", "radar", "view", "alerts", "wifi", "data", "device"};
  for (int i = 0; i < static_cast<int>(SheetPage::Count); ++i) {
    settings_sheet_open(static_cast<SheetPage>(i), false);
    char name[40];
    snprintf(name, sizeof name, "settings_%s", PAGES[i]);
    shot(dir, name);
  }
  settings_sheet_show_licence();
  shot(dir, "settings_licence");
  settings_sheet_close(false);
  settings_sheet_open(SheetPage::Data, false);
  settings_sheet_show_keypad(true);
  shot(dir, "settings_keypad");
  settings_sheet_show_keypad(false);
  // The owner's own receiver as the feed, and the keyboard its address is typed on.
  {
    const Settings kept = s_settings;
    s_settings.feed = FeedChoice::Local;
    snprintf(s_settings.local_host, sizeof s_settings.local_host, "adsbpi.lan:8080");
    sheet_bridge_push();
    settings_sheet_open(SheetPage::Data, false);
    shot(dir, "settings_data_local");
    settings_sheet_show_entry(SheetEntry::Receiver);
    shot(dir, "settings_receiver");
    settings_sheet_close(false);
    s_settings = kept;
    sheet_bridge_push();
    settings_sheet_open(SheetPage::Data, false);
  }
  settings_sheet_show_entry(SheetEntry::PlaceName);
  shot(dir, "settings_place_name");
  settings_sheet_close(false);
  settings_sheet_open(SheetPage::Data, false);
  settings_sheet_show_picker();
  sim_backend_delay(1300);
  shot(dir, "settings_wifi_picker");
  settings_sheet_show_password("Home WiFi Guest", true);
  settings_sheet_type_password("correct horse");
  shot(dir, "settings_wifi_password");
  settings_sheet_close(false);
  settings_sheet_open(SheetPage::Device, false);
  settings_sheet_show_entry(SheetEntry::DeviceName);
  shot(dir, "settings_device_name");
  settings_sheet_close(false);
  // The crash view at its fullest: a crash saved, and the memory record from
  // before the restart as well as since.
  {
    SheetCrash crash;
    crash.restart = SheetRestart::Crash;
    crash.saved = true;
    crash.this_build = true;
    snprintf(crash.build, sizeof crash.build, "4e72aa091c3d5e6f");
    snprintf(crash.task, sizeof crash.task, "sdio_rx_buf");
    crash.mcause = 2;
    crash.pc = 0x4ff087d6;
    crash.ra = 0x4ff0878c;
    crash.sp = 0x4ff38670;
    const uint32_t stack[] = {0x4ff11266, 0x4ff0a13e, 0x4ff0f886, 0x4fc1a058,
                              0x4ff017c2, 0x4ff0a220, 0x40048f60, 0x400bbdc8};
    for (uint32_t word : stack) crash.stack[crash.stack_count++] = word;
    snprintf(crash.memory_before, sizeof crash.memory_before,
             "Largest block fell to 2 KB at 7 h 48 min, during a photograph.\n"
             "Kept, in KB: readings 3, follow 0, lookups 1,\n"
             "photographs 61, rain 0, update checks 2.");
    // The screen as it is now, described as the panel would keep it.
    app_ui_describe(crash.view_before, sizeof crash.view_before);
    const size_t n = strlen(crash.view_before);
    snprintf(crash.view_before + n, sizeof crash.view_before - n, "\nSettings open on Device.");
    printf("[sim] screen record: %s\n", crash.view_before);
    settings_sheet_set_crash(crash);
  }
  settings_sheet_open(SheetPage::Device, false);
  settings_sheet_show_crash();
  shot(dir, "settings_crash");
  settings_sheet_close(false);
  return 0;
}

}  // namespace

int main(int argc, char** argv) {
  setvbuf(stdout, nullptr, _IOLBF, 0);
  const char* shot_dir = nullptr;
  // --demo plays a tap-through by itself, for recording: an aircraft is opened
  // after a few seconds and tracked a few seconds later.
  bool demo = false;
  // --follow FLIGHT finds a flight and follows it, as if it had been typed.
  // --map N steps the map out (or in) N times; --lose S makes the mock flight go quiet.
  const char* follow_query = nullptr;
  int follow_zoom = 0;
  uint32_t demo_hex = 0;
  int demo_step = 0;
  // A sample home in southern England, used when none is given.
  s_settings.has_home = true;
  s_settings.home_lat = 51.28;
  s_settings.home_lon = -0.78;

  for (int i = 1; i < argc; ++i) {
    if (!strcmp(argv[i], "--selftest")) return selftest_run();
    else if (!strcmp(argv[i], "--emergency")) s_mock.emergency = true;
    else if (!strcmp(argv[i], "--shot") && i + 1 < argc) shot_dir = argv[++i];
    else if (!strcmp(argv[i], "--demo")) demo = true;
    else if (!strcmp(argv[i], "--follow") && i + 1 < argc) follow_query = argv[++i];
    else if (!strcmp(argv[i], "--lose") && i + 1 < argc) s_fol.lose_after_s = atoi(argv[++i]);
    else if (!strcmp(argv[i], "--map") && i + 1 < argc) follow_zoom = atoi(argv[++i]);
    else if (!strcmp(argv[i], "--range") && i + 1 < argc) s_settings.range_nm = static_cast<uint16_t>(atoi(argv[++i]));
    else if (!strcmp(argv[i], "--local") && i + 1 < argc) {
      // The owner's own receiver in place of adsb.fi, for --live.
      const char* why = "";
      if (!feed_local_clean(argv[++i], s_settings.local_host, sizeof s_settings.local_host, &why)) {
        fprintf(stderr, "--local: %s\n", why);
        return 2;
      }
      s_settings.feed = FeedChoice::Local;
    }
    else if (!strcmp(argv[i], "--types")) s_settings.label_line = LabelLine::Type;
    else if (!strcmp(argv[i], "--rain")) s_settings.show_rain = true;
    else if (!strcmp(argv[i], "--colour")) s_settings.map_fill = true;
    else if (!strcmp(argv[i], "--range") && i + 1 < argc) s_settings.range_nm = static_cast<uint16_t>(atoi(argv[++i]));
    else if (!strcmp(argv[i], "--symbols")) s_settings.symbols_by_type = true;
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

  // The pictures are of a busy 50 nm scope with plain darts, the aircraft on
  // the ground shown and the map in lines, whatever a fresh panel starts with.
  s_settings.range_nm = 50;
  s_settings.symbols_by_type = false;
  s_settings.show_ground = true;
  s_settings.map_fill = false;

  // The sample home is the first of the six places; a second shows the selector.
  places_make_sane(s_settings);
  snprintf(s_settings.places[1].name, sizeof s_settings.places[1].name, "Caravan");
  s_settings.places[1].set = true;
  s_settings.places[1].lat = 52.94;
  s_settings.places[1].lon = 1.21;

  lv_init();
  if (!sim_backend_begin()) return 1;
  curl_global_init(CURL_GLOBAL_DEFAULT);
  s_store.set_home({s_settings.home_lat, s_settings.home_lon});
  app_ui_begin(lv_scr_act(), &s_store, &s_settings, &s_alerts, &kHost);
  sheet_begin(true);

  if (shot_dir && s_live && follow_query) {
    // A real flight, found and looked up, as one picture.
    app_ui_follow(follow_query);
    settle(3);
    follow_step();
    for (int i = 0; i < follow_zoom; ++i) app_ui_step_range(1);
    for (int i = 0; i > follow_zoom; --i) app_ui_step_range(-1);
    settle(5);
    shot(shot_dir, "live_follow");
    sim_backend_end();
    return 0;
  }
  if (shot_dir && s_live) {
    // One real reading and one real lookup, as pictures: the nearest aircraft
    // with a callsign is opened.
    poll(0);
    shot(shot_dir, "live_main");
    for (const Aircraft& ac : s_store.all()) {
      if (ac.flight[0] != '\0' && !ac.on_ground) {
        app_ui_select(ac.hex);
        break;
      }
    }
    shot(shot_dir, "live_detail");
    sim_backend_end();
    return 0;
  }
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
    if (follow_query != nullptr && s_clock_ms > 3000) {
      app_ui_follow(follow_query);
      for (int i = 0; i < follow_zoom; ++i) app_ui_step_range(1);
      for (int i = 0; i > follow_zoom; --i) app_ui_step_range(-1);
      follow_query = nullptr;
    }
    if (s_fol.on) {
      // While a flight is followed the aircraft near home are not asked for.
      follow_step();
    } else if (!polled || s_clock_ms - last_poll >= every) {
      polled = true;
      last_poll = s_clock_ms;
      poll((s_clock_ms - 1000) / 1000.0);
    }
    const time_t now = time(nullptr);
    const struct tm* local = localtime(&now);
    app_ui_set_clock(local->tm_hour, local->tm_min);

    const int key = sim_backend_take_key();
    // While something is being typed on the sheet, the keyboard types into it.
    if (key != 0 && settings_sheet_typing()) {
      settings_sheet_type_key(key);
    } else switch (key) {
      case 'l': app_ui_show_list(); break;
      case 's':
        if (settings_sheet_is_open()) settings_sheet_close(true);
        else settings_sheet_open(settings_sheet_page(), true);
        break;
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
    if (demo && demo_step == 0 && s_clock_ms > 7000) {
      // The fastest airborne aircraft with a callsign: the one that moves most.
      float best = 0;
      for (const Aircraft& ac : s_store.all()) {
        if (ac.flight[0] != '\0' && !ac.on_ground && ac.has_pos && ac.dist_nm < 30 && ac.gs > best) {
          best = ac.gs;
          demo_hex = ac.hex;
        }
      }
      if (demo_hex != 0) app_ui_select(demo_hex);
      demo_step = 1;
    } else if (demo && demo_step == 1 && s_clock_ms > 14000) {
      if (demo_hex != 0) app_ui_track(demo_hex);
      demo_step = 2;
    }
    sheet_tick();
    app_ui_tick(s_clock_ms);
    lv_timer_handler();
    sim_backend_delay(5);
  }
  sim_backend_end();
  return 0;
}
