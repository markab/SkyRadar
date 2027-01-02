// SkyRadar on the panel: boot, then one loop on core 1 that draws, and hands
// what the network task (device/poller.cpp, core 0) has read to the screens.
//
// The screens and all the logic behind them are Arduino-free (src/core, src/ui,
// src/ui_panel) and run unchanged in the simulator. This file and src/device are
// the only parts that know about the board.

#include <Arduino.h>
#include <WiFi.h>
#include <Wire.h>
#include <lvgl.h>
#include <time.h>

#include <vector>

#include "esp_heap_caps.h"

#include "board_config.h"
#include "core/aircraft.h"
#include "core/alert_engine.h"
#include "core/timezones.h"
#include "device/crash_report.h"
#include "device/hosted_buffers.h"
#include "device/net.h"
#include "device/poller.h"
#include "device/power.h"
#include "device/presence.h"
#include "device/settings.h"
#include "device/sound.h"
#include "device/updater.h"
#include "device/updater_progress.h"
#include "display.h"
#include "display_dsi.h"
#include "screen_window.h"
#include "touch.h"
#include "ui/app_ui.h"
#include "ui_panel/settings_sheet.h"
#include "ui_panel/sheet_bridge.h"

namespace {

// How often the status lines (feed, clock, banner) are refreshed.
constexpr uint32_t STATUS_REFRESH_MS = 500;
// The feed is called a problem once it has been quiet this long.
constexpr uint32_t FEED_STALE_MS = 45000;

AircraftStore* s_store = nullptr;
AlertEngine s_alerts;

// ------------------------------------------------------------ quiet hours ---

bool clock_is_set() {
  return time(nullptr) > 1704067200;  // 1 Jan 2024: NTP has landed
}

// Inside the overnight hours the owner set, by the panel's own time zone.
bool in_overnight_window() {
  const Settings& settings = settings_get();
  if (!settings.off_set || !clock_is_set()) {
    return false;
  }
  const time_t now = time(nullptr);
  struct tm local;
  localtime_r(&now, &local);
  return screen_window_contains(settings.off_start, settings.off_end,
                                static_cast<uint16_t>(local.tm_hour * 60 + local.tm_min));
}

bool room_is_empty() {
  const PresenceStatus room = presence_status();
  return room.connected && !room.present;
}

void apply_time_zone() {
  setenv("TZ", kTimeZones[timezone_index(settings_get().tz)].posix, 1);
  tzset();
}

// -------------------------------------------------- what the screens ask ---

void host_request_lookup(uint32_t hex, const char* flight) {
  if (!settings_get().routes_on) {
    LookupInfo none;
    none.state = LookupInfo::kNotFound;
    app_ui_set_lookup(hex, none);
    return;
  }
  poller_request_lookup(hex, flight);
}

// Something that changes what is read (home, range, the alert circle) or how
// it is judged. Shared by the radar's own buttons and the sheet.
// What the settings were when last acted on, to tell what a change touched.
struct Applied {
  bool home = false;
  double lat = 0, lon = 0;
  uint16_t radius = 0;
  char tz[sizeof(Settings::tz)] = "";
} s_applied;

// At boot: the settings as loaded are already in force.
void note_settings() {
  const Settings& settings = settings_get();
  s_applied.home = settings.has_home;
  s_applied.lat = settings.home_lat;
  s_applied.lon = settings.home_lon;
  s_applied.radius = static_cast<uint16_t>(feed_radius_nm(settings));
  snprintf(s_applied.tz, sizeof(s_applied.tz), "%s", settings.tz);
}

void apply_settings() {
  const Settings& settings = settings_get();
  settings_changed();

  const bool moved = settings.has_home != s_applied.home || settings.home_lat != s_applied.lat ||
                     settings.home_lon != s_applied.lon;
  if (moved) {
    // Everything known was measured from the old place.
    s_store->clear();
    s_store->set_home({settings.home_lat, settings.home_lon});
  }
  const bool wider = feed_radius_nm(settings) != s_applied.radius;
  if (moved || wider) {
    poller_wake();
  }
  if (strcmp(s_applied.tz, settings.tz) != 0) {
    apply_time_zone();
  }
  note_settings();
  // What is already inside a changed circle is not news.
  s_alerts.reseed();
}

// The radar's own controls changed a setting (the range buttons).
void host_settings_changed() {
  apply_settings();
  sheet_bridge_push();
}

void host_open_settings() {
  settings_sheet_open(settings_sheet_page(), true);
}

// Whether an alert may sound and light the screen now: in the overnight hours
// and in an empty room that is the owner's choice, one switch for each.
bool alerts_allowed_now() {
  const Settings& settings = settings_get();
  return (!in_overnight_window() || settings.al_quiet) && (!room_is_empty() || settings.al_empty);
}

// The alert sounds break the quiet where the owner allows; the rest are plain.
void host_play_cue(uint8_t cue) {
  const bool alert = cue == kCueMilitary || cue == kCueEmergency;
  sound_play(cue, alert && alerts_allowed_now());
}

// An alert wants the screen. Overnight that is the owner's choice. (With the
// screen off and that choice off, the feed is not read, so none arrives.)
void host_wake_screen() {
  if (!alerts_allowed_now()) {
    return;
  }
  lv_disp_trig_activity(nullptr);
  display_set_sleep(false);
  display_set_brightness(settings_get().bright);
}

void host_request_photo(uint32_t hex) {
  poller_request_photo(hex, kPhotoBoxW, kPhotoBoxH);
}

void host_follow_start(const char* query, uint32_t hex) {
  poller_follow_start(query, hex);
}

void host_follow_stop() {
  poller_follow_stop();
}

void host_request_rain(const RainPlan& plan) {
  poller_request_rain(plan);
}

const AppHost HOST = {host_request_lookup, host_settings_changed, host_open_settings,
                      host_play_cue,       host_wake_screen,      host_request_photo,
                      host_follow_start,   host_follow_stop,      host_request_rain};

// ------------------------------------------------------ the settings sheet ---

// The sheet changed something.
void sheet_settings_changed() {
  apply_settings();
  display_set_brightness(settings_get().bright);
  app_ui_settings_changed();
}

bool sheet_set_device_name(const char* name, char* error, size_t size) {
  char clean[sizeof(Settings::hostname)];
  if (!settings_clean_hostname(name, clean, sizeof(clean))) {
    snprintf(error, size, "That leaves nothing to use as a name");
    return false;
  }
  snprintf(settings_edit().hostname, sizeof(Settings::hostname), "%s", clean);
  settings_changed();
  Serial.printf("[settings] device name %s, from the next boot\n", clean);
  return true;
}

void push_wifi() {
  SheetWifi wifi;
  wifi.connected = WiFi.status() == WL_CONNECTED;
  if (wifi.connected) {
    snprintf(wifi.ssid, sizeof(wifi.ssid), "%s", WiFi.SSID().c_str());
    wifi.rssi = static_cast<int8_t>(WiFi.RSSI());
    wifi.channel = static_cast<uint8_t>(WiFi.channel());
    snprintf(wifi.ip, sizeof(wifi.ip), "%s", WiFi.localIP().toString().c_str());
  }
  const int saved = net_saved_count();
  for (int i = 0; i < saved && i < SHEET_MAX_NETWORKS; ++i) {
    SheetNetwork& network = wifi.saved[i];
    const String ssid = net_saved_ssid(i);
    snprintf(network.ssid, sizeof(network.ssid), "%s", ssid.c_str());
    // The one in use is in range by definition; the rest as of the last scan.
    if (wifi.connected && ssid == WiFi.SSID()) {
      network.rssi = wifi.rssi;
      network.in_range = true;
    } else {
      network.in_range = net_scan_rssi(ssid, &network.rssi);
    }
    wifi.saved_count = static_cast<uint8_t>(i + 1);
  }
  settings_sheet_set_wifi(wifi);
}

bool is_saved(const String& ssid) {
  for (int i = 0; i < net_saved_count(); ++i) {
    if (net_saved_ssid(i) == ssid) {
      return true;
    }
  }
  return false;
}

// Pushed only when something changed, so a picker being scrolled is not rebuilt
// under the finger.
void push_scan() {
  static bool last_running = false;
  static int last_count = -1;
  NetScanResult found[SHEET_MAX_SCAN];
  const int count = net_scan_results(found, SHEET_MAX_SCAN);
  const bool running = net_scan_running();
  if (running == last_running && count == last_count) {
    return;
  }
  last_running = running;
  last_count = count;
  SheetScan scan;
  scan.running = running;
  for (int i = 0; i < count; ++i) {
    SheetScanResult& result = scan.results[i];
    snprintf(result.ssid, sizeof(result.ssid), "%s", found[i].ssid.c_str());
    result.rssi = found[i].rssi;
    result.secure = found[i].secure;
    result.saved = is_saved(found[i].ssid);
  }
  scan.count = static_cast<uint8_t>(count);
  settings_sheet_set_scan(scan);
}

void push_join() {
  static NetJoin last = NetJoin::Idle;
  const NetJoin state = net_join_state();
  if (state == last) {
    return;
  }
  last = state;
  SheetJoinStatus join;
  join.state = state == NetJoin::Joining  ? SheetJoin::Joining
               : state == NetJoin::Joined ? SheetJoin::Joined
               : state == NetJoin::Failed ? SheetJoin::Failed
                                          : SheetJoin::Idle;
  snprintf(join.message, sizeof(join.message), "%s", net_join_error().c_str());
  settings_sheet_set_join(join);
  if (state == NetJoin::Joined) {
    push_wifi();
  }
}

void push_presence() {
  const PresenceStatus room = presence_status();
  SheetPresence presence;
  presence.connected = room.connected;
  presence.present = room.present;
  presence.empty_for_s = room.present ? 0 : (millis() - room.last_present_ms) / 1000;
  presence.has_distance = room.has_distance;
  presence.distance_cm = room.distance;
  settings_sheet_set_presence(presence);
}

// Internal RAM can end up in pieces too small for a secure connection: seen
// on a panel after eight hours, the largest block 30 KB, every reading and
// update check failing for four and a half hours. Nothing puts the pieces back
// together but a fresh start, so after ten minutes of it the panel restarts
// itself, and says so under Last restart. A panel that simply has no
// internet keeps its memory whole and is left alone.
constexpr uint32_t STARVED_BLOCK_BYTES = 40 * 1024;
constexpr uint32_t STARVED_RESTART_MS = 10 * 60 * 1000;

bool s_restarted_itself = false;

void restart_if_starved() {
  static uint32_t since = 0;
  const PollStatus poll = poller_status();
  const bool starved = net_state() == NetState::Connected && poll.failures >= 3 &&
                       heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL) < STARVED_BLOCK_BYTES &&
                       !updater_writing_flash() && !updater_wants_internal_ram();
  if (!starved) {
    since = 0;
    return;
  }
  if (since == 0) since = millis() | 1u;
  if (millis() - since < STARVED_RESTART_MS) return;
  crash_report_mark_low_memory();
  settings_flush();
  net_restart("internal RAM too broken up to connect");
}

void push_device() {
  // The largest free block of internal RAM at its lowest since start-up.
  // esp-hosted needs one block as big as the largest burst the C6 sends.
  static uint32_t largest_low = 0;
  static uint32_t largest_low_at_s = 0;
  static NetJob largest_low_job = NetJob::Count;
  const uint32_t largest = heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL);
  int32_t kept[static_cast<int>(NetJob::Count)];
  NetJob running = NetJob::Count;
  poller_job_memory(kept, &running);
  if (largest_low == 0 || largest < largest_low) {
    largest_low = largest;
    largest_low_at_s = millis() / 1000;
    largest_low_job = running;
  }

  SheetDevice device;
  snprintf(device.firmware, sizeof(device.firmware), "%s", PUCK_FW_VERSION);
  // Bare: the sheet adds ".local" where it shows the address.
  snprintf(device.host, sizeof(device.host), "%s", net_name().c_str());
  // Registered once, at boot, so a saved new name waits for a restart.
  device.host_pending = net_name() != settings_get().hostname;
  snprintf(device.ip, sizeof(device.ip), "%s", net_ip().c_str());
  // The C6's station MAC: the radio's, since the P4 has none of its own.
  snprintf(device.mac, sizeof(device.mac), "%s", WiFi.macAddress().c_str());
  device.uptime_s = millis() / 1000;
  device.internal_free = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
  device.internal_largest = largest;
  device.internal_largest_low = largest_low;
  {
    static const char* const JOB[] = {"a reading", "following a flight", "a route lookup",
                                      "a photograph", "rain", "an update check"};
    auto kb = [](int32_t bytes) { return static_cast<int>(bytes / 1024); };
    const unsigned h = largest_low_at_s / 3600, m = (largest_low_at_s / 60) % 60;
    char during[40] = "";
    if (largest_low_job != NetJob::Count)
      snprintf(during, sizeof(during), ", during %s", JOB[static_cast<int>(largest_low_job)]);
    snprintf(device.memory, sizeof(device.memory),
             "Largest block fell to %u KB at %u h %u min%s.\n"
             "Kept, in KB: readings %d, follow %d, lookups %d,\n"
             "photographs %d, rain %d, update checks %d.",
             static_cast<unsigned>(largest_low / 1024), h, m, during,
             kb(kept[0]), kb(kept[1]), kb(kept[2]), kb(kept[3]), kb(kept[4]), kb(kept[5]));
    crash_report_keep_memory(device.memory);
  }
  {
    static const char* const PAGE[] = {"Display", "Sound", "Radar", "View", "Alerts", "WiFi", "Data", "Device"};
    char view[240];
    app_ui_describe(view, sizeof(view));
    if (settings_sheet_is_open()) {
      const unsigned page = static_cast<unsigned>(settings_sheet_page());
      const size_t n = strlen(view);
      snprintf(view + n, sizeof(view) - n, "\nSettings open on %s.", page < 8 ? PAGE[page] : "?");
    }
    crash_report_keep_view(view);
  }
  device.psram_free = heap_caps_get_free_size(MALLOC_CAP_SPIRAM);
  device.psram_total = heap_caps_get_total_size(MALLOC_CAP_SPIRAM);
  device.wifi_connected = WiFi.status() == WL_CONNECTED;
  device.rssi = device.wifi_connected ? static_cast<int8_t>(WiFi.RSSI()) : 0;

  const PollStatus poll = poller_status();
  device.ever_read = poll.ever_ok;
  device.last_read_age_s = poll.ever_ok ? (millis() - poll.last_ok_ms) / 1000 : 0;
  device.failures_in_a_row = poll.failures;
  snprintf(device.last_result, sizeof(device.last_result), "%s", poll.last_error);
  snprintf(device.feed_name, sizeof(device.feed_name), "%s", feed_provider_name(poll.provider));

  const UpdateStatus update = updater_status();
  switch (update.state) {
    case UpdateState::Idle:
      device.update = SheetUpdate::Idle;
      break;
    case UpdateState::Checking:
      device.update = SheetUpdate::Checking;
      break;
    case UpdateState::UpToDate:
      device.update = SheetUpdate::UpToDate;
      break;
    case UpdateState::Available:
      device.update = SheetUpdate::Available;
      break;
    case UpdateState::Downloading:
      device.update = SheetUpdate::Installing;
      break;
    case UpdateState::Failed:
      device.update = SheetUpdate::Failed;
      break;
  }
  snprintf(device.update_version, sizeof(device.update_version), "%s",
           update.latest_version.c_str());
  snprintf(device.update_detail, sizeof(device.update_detail), "%s", update.message.c_str());
  device.update_percent = updater_progress_percent();
  device.update_writing = updater_writing_flash();
  device.auto_check = settings_get().updates_auto;
  settings_sheet_set_device(device);
}

void sheet_begin() {
  SheetActions actions;
  SheetBridgeHost bridge;
  bridge.settings_changed = sheet_settings_changed;
  bridge.preview_brightness = [](uint8_t level) { display_set_brightness(level); };
  bridge.play_cue = [](uint8_t cue) { sound_preview(cue); };
  sheet_bridge_begin(&settings_edit(), bridge, &actions);

  actions.forget_network = [](const char* ssid) {
    net_forget(String(ssid));
    push_wifi();
  };
  actions.start_scan = []() { net_scan_start(); };
  actions.join_network = [](const char* ssid, const char* password) {
    net_join(String(ssid), String(password));
  };
  actions.set_device_name = sheet_set_device_name;
  actions.set_auto_check = [](bool enabled) {
    settings_edit().updates_auto = enabled;
    settings_changed();
  };
  actions.check_update = []() { updater_request_check(true); };
  actions.install_update = []() { updater_request_apply(); };
  actions.restart = []() {
    Serial.println("[settings] restart from the settings sheet");
    settings_flush();
    delay(300);
    net_restart("Restart on the settings sheet");
  };

  settings_sheet_create(lv_scr_act(), actions);
  sheet_bridge_push();
  push_wifi();
  push_device();
  SheetCrash crash;
  crash_report_read(&crash);
  settings_sheet_set_crash(crash);
  s_restarted_itself = crash.restart == SheetRestart::LowMemory;
}

void sheet_loop() {
  // Scan and join progress at loop rate: someone is watching for it.
  push_scan();
  push_join();

  // First boot, in two steps, each offered once: with no network saved the
  // picker comes up; once online with no home set, the Data page does.
  static bool picker_offered = false;
  static bool home_offered = false;
  if (net_state() == NetState::NoNetworks) {
    if (!picker_offered && !settings_sheet_is_open()) {
      picker_offered = true;
      settings_sheet_show_picker();
    }
  } else {
    picker_offered = false;
    if (net_state() == NetState::Connected && !settings_get().has_home && !home_offered &&
        !settings_sheet_is_open()) {
      home_offered = true;
      settings_sheet_open(SheetPage::Data, true);
    }
  }

  // An install borrows the draw buffer's internal RAM (updater.cpp). Moved here
  // because this is the LVGL thread, and only when the request changes.
  static bool buffer_lent = false;
  if (updater_wants_internal_ram() != buffer_lent) {
    buffer_lent = updater_wants_internal_ram();
    display_use_internal_buffer(!buffer_lent);
  }

  // Install progress moves quickly enough to be worth more than once a second.
  static int8_t last_percent = -1;
  static bool last_writing = false;
  if (updater_progress_percent() != last_percent || updater_writing_flash() != last_writing) {
    last_percent = updater_progress_percent();
    last_writing = updater_writing_flash();
    push_device();
  }

  static uint32_t last = 0;
  if (millis() - last < 1000) {
    return;
  }
  last = millis();
  push_wifi();
  push_device();
  push_presence();
  restart_if_starved();
}

// ------------------------------------------------------------ the backlight ---

void apply_idle_dim() {
  const Settings& settings = settings_get();
  if (settings.dim_s == 0) {
    return;
  }
  const bool should_dim = lv_disp_get_inactive_time(nullptr) > settings.dim_s * 1000u;
  static bool dimmed = false;
  if (should_dim != dimmed) {
    dimmed = should_dim;
    display_set_brightness(dimmed ? settings.dim_bright : settings.bright);
  }
}

// Off overnight, and off while the room sensor has seen nobody for a while. A
// touch, someone walking in, or an alert that is allowed to, lights it again.
void apply_screen_schedule() {
  const Settings& settings = settings_get();
  const bool overnight = in_overnight_window();

  const PresenceStatus room = presence_status();
  const uint32_t empty_after_ms = settings.pres_off_s * 1000u;
  const bool empty_room = settings.pres_off_s > 0 && room.connected && !room.present &&
                          millis() - room.last_present_ms >= empty_after_ms;

  if (!overnight && !empty_room) {
    display_set_sleep(false);
    return;
  }
  // Overnight a touch buys a short look; an empty room goes dark only after
  // the same quiet it took to call it empty. The same test lights a screen
  // that is off: a touch (or an alert, which counts as one) resets the quiet.
  const uint32_t hold_ms = overnight ? PUCK_SCREEN_WAKE_S * 1000u : empty_after_ms;
  const bool sleep = lv_disp_get_inactive_time(nullptr) >= hold_ms;
  if (!sleep && display_asleep()) {
    // The touch that lights the screen landed on glass nobody could read:
    // it only wakes, and presses nothing.
    for (lv_indev_t* indev = lv_indev_get_next(nullptr); indev != nullptr; indev = lv_indev_get_next(indev)) {
      lv_indev_wait_release(indev);
    }
  }
  display_set_sleep(sleep);
}

// With the screen off there is nobody to show aircraft to, so the feed is not
// read: unless the owner wants alerts then, which need it.
void apply_feed_pause() {
  const Settings& settings = settings_get();
  const bool alerts_wanted = alerts_allowed_now() && (settings.al_mil || settings.al_emerg);
  const bool pause = display_asleep() && !alerts_wanted;
  static bool paused = false;
  if (pause == paused) {
    return;
  }
  paused = pause;
  poller_set_paused(pause);
  if (!pause) {
    // Who arrived in the dark is not news: the first reading back is a seed.
    s_alerts.reseed();
  }
}

// ----------------------------------------------------------------- the feed ---

// A new reading from the network task: into the store, past the alert rules,
// on to the screens.
void take_reading() {
  static std::vector<AircraftFix> fixes;
  if (!poller_take(&fixes)) {
    return;
  }
  const uint32_t now = millis();
  static size_t known = 0;
  s_store->apply(fixes, now);
  const AlertEvent event = s_alerts.evaluate(s_store->all(), settings_get(), now);
  app_ui_on_poll(event, now);

  // The soft tick for an aircraft coming on to the radar. Not on the first
  // reading, when all of them are new.
  static bool first = true;
  if (!first && s_store->all().size() > known) {
    sound_play(kCueNewAircraft);
  }
  first = false;
  known = s_store->all().size();
}

void take_lookup() {
  uint32_t hex = 0;
  LookupInfo info;
  if (poller_take_lookup(&hex, &info)) {
    app_ui_set_lookup(hex, info);
  }
  PhotoImage photo;
  if (poller_take_photo(&hex, &photo)) {
    app_ui_set_photo(hex, photo);
  }
  RainMap rain;
  if (poller_take_rain(&rain)) {
    app_ui_set_rain(&rain);
  }
  FollowReport report;
  while (poller_take_follow(&report)) {
    app_ui_follow_report(report);
  }
}

void refresh_status() {
  const PollStatus poll = poller_status();
  FeedStatus feed;
  feed.source = feed_provider_name(poll.provider);
  feed.last_ok_ms = poll.ever_ok ? poll.last_ok_ms : 0;
  feed.wifi = net_state() == NetState::Connected;

  const uint32_t quiet_for = poll.ever_ok ? millis() - poll.last_ok_ms : millis();
  if (feed.wifi && settings_get().has_home && poll.failures > 0 && quiet_for > FEED_STALE_MS) {
    feed.problem = true;
    feed_trouble(poll.provider, poll.failed_feeds, poll.last_error, poll.low_memory, feed.message,
                 sizeof(feed.message));
  }
  app_ui_set_feed(feed);

  if (clock_is_set()) {
    const time_t now = time(nullptr);
    struct tm local;
    localtime_r(&now, &local);
    app_ui_set_clock(local.tm_hour, local.tm_min);
  } else {
    app_ui_set_clock(-1, 0);
  }
}

// --------------------------------------------------------------------- boot ---

void log_stage(const char* stage) {
  Serial.printf("[boot] %-12s %6lu ms  internal %u B (largest %u)  dma %u B\n", stage,
                static_cast<unsigned long>(millis()),
                static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)),
                static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL)),
                static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_DMA)));
}

void log_boot_banner() {
  Serial.printf("\nSkyRadar %s (%s)\n", PUCK_FW_VERSION, PUCK_BOARD_SLUG);
  Serial.printf("[chip] %s rev %d, %d MHz, flash %u MB, PSRAM %u MB, free heap %u B\n",
                ESP.getChipModel(), ESP.getChipRevision(), getCpuFrequencyMhz(),
                static_cast<unsigned>(ESP.getFlashChipSize() / (1024 * 1024)),
                static_cast<unsigned>(ESP.getPsramSize() / (1024 * 1024)),
                static_cast<unsigned>(ESP.getFreeHeap()));
}

}  // namespace

void setup() {
  Serial.begin(PUCK_SERIAL_BAUD);
  delay(200);
  log_boot_banner();
  // First, while internal RAM is still in one piece.
  hosted_buffers_begin();

  Wire.begin(PUCK_I2C_SDA, PUCK_I2C_SCL, PUCK_I2C_HZ);
  touch_scan_i2c();

  settings_begin();
  note_settings();
  apply_time_zone();
  log_stage("settings");

  lv_init();
  if (!display_begin(0)) {
    Serial.println("[boot] display bring-up failed, halting");
    while (true) {
      delay(1000);
    }
  }
  touch_begin();
  touch_set_orientation(0);
  log_stage("display");

  power_begin();
  presence_begin();
  sound_begin();
  // The tap sound, for every touch that lands on something.
  for (lv_indev_t* indev = lv_indev_get_next(nullptr); indev != nullptr;
       indev = lv_indev_get_next(indev)) {
    if (indev->driver->type == LV_INDEV_TYPE_POINTER) {
      indev->driver->feedback_cb = [](lv_indev_drv_t* /*driver*/, uint8_t event) {
        if (event == LV_EVENT_CLICKED) {
          sound_play(kCueTap);
        }
      };
    }
  }

  // The store holds up to 512 aircraft and their trails: PSRAM's job.
  void* block = heap_caps_malloc(sizeof(AircraftStore), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  s_store = block != nullptr ? new (block) AircraftStore() : new AircraftStore();
  s_store->set_home({settings_get().home_lat, settings_get().home_lon});

  app_ui_begin(lv_scr_act(), s_store, &settings_edit(), &s_alerts, &HOST);
  log_stage("ui");
  sheet_begin();
  log_stage("sheet");
  app_ui_show_splash(PUCK_FW_VERSION);
  display_set_brightness(settings_get().bright);
  lv_timer_handler();
  log_stage("first frame");
  // Not for a restart the panel made on its own, which may be in the night.
  if (!s_restarted_itself) sound_play(kCueStartup);

  net_begin();
  log_stage("net");
  poller_begin();
  updater_begin();
  log_stage("poller");

  Serial.println("[boot] ready");
}

void loop() {
  power_loop();
  presence_loop();

  // Someone walking in counts as activity, so the screen lights before a touch.
  static bool was_present = false;
  const PresenceStatus room = presence_status();
  const bool present = room.connected && room.present;
  if (present && !was_present) {
    lv_disp_trig_activity(nullptr);
  }
  was_present = present;

  // A touch (or the above) ends a dim at once.
  if (lv_disp_get_inactive_time(nullptr) < 100) {
    display_set_brightness(settings_get().bright);
  }

  net_loop();
  settings_loop();
  sheet_loop();

  take_reading();
  take_lookup();

  static uint32_t last_status = 0;
  if (millis() - last_status >= STATUS_REFRESH_MS) {
    last_status = millis();
    refresh_status();
  }

  apply_idle_dim();
  apply_screen_schedule();
  apply_feed_pause();
  sound_set_quiet(in_overnight_window() || room_is_empty() || updater_wants_internal_ram());

  // How long the screen work takes, said every 10 s: the worst and the average
  // pass, and the least internal RAM there has been. A pass much over 30 ms is
  // one a finger can feel.
  static uint32_t perf_since = 0, perf_passes = 0, perf_worst_us = 0;
  static uint64_t perf_total_us = 0;
  const uint32_t pass_started = micros();
  app_ui_tick(millis());
  lv_timer_handler();
  const uint32_t pass_us = micros() - pass_started;
  perf_total_us += pass_us;
  ++perf_passes;
  if (pass_us > perf_worst_us) perf_worst_us = pass_us;
  if (millis() - perf_since >= 10000) {
    Serial.printf("[perf] screen pass avg %lu us, worst %lu us, %lu passes/s; internal %u B free (least ever %u); "
                  "largest WiFi burst %u B, %u over, %u spare packets used\n",
                  static_cast<unsigned long>(perf_total_us / perf_passes),
                  static_cast<unsigned long>(perf_worst_us),
                  static_cast<unsigned long>(perf_passes / 10),
                  static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)),
                  static_cast<unsigned>(heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL)),
                  static_cast<unsigned>(hosted_buffers_largest()), static_cast<unsigned>(hosted_buffers_overflows()),
                  static_cast<unsigned>(hosted_buffers_spare_used()));
    perf_since = millis();
    perf_passes = 0;
    perf_worst_us = 0;
    perf_total_us = 0;
  }
  delay(5);
}
