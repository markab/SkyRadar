#include "settings.h"

#include <Arduino.h>
#include <Preferences.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

#include <ctype.h>
#include <string.h>

namespace {

constexpr const char* NAMESPACE = "skyradar";
// How long after the last change the write to flash waits.
constexpr uint32_t SAVE_AFTER_MS = 1500;

Settings s_settings;
Settings s_published;
SemaphoreHandle_t s_lock = nullptr;
bool s_dirty = false;
uint32_t s_dirty_ms = 0;

// One pass over every field, reading or writing. Keys are NVS's 15 characters
// at most, and are never renamed: a new meaning gets a new key.
template <typename Store>
void each_field(Store& io, Settings& s) {
  io.u8("bright", s.bright);
  io.u8("dim_bright", s.dim_bright);
  io.u16("dim_s", s.dim_s);
  io.u16("pres_off_s", s.pres_off_s);
  io.flag("off_set", s.off_set);
  io.u16("off_start", s.off_start);
  io.u16("off_end", s.off_end);
  io.text("tz", s.tz, sizeof(s.tz));

  io.u8("snd_vol", s.snd_vol);
  io.u8("snd_mask", s.sound_mask);

  io.u16("range_nm", s.range_nm);
  io.as_u8("units", s.units);
  io.flag("show_rings", s.show_rings);
  io.flag("show_coast", s.show_coast);
  io.flag("show_borders", s.show_borders);
  io.flag("map_fill", s.map_fill);
  io.flag("show_rain", s.show_rain);
  io.flag("fol_route", s.follow_route);
  io.flag("show_airports", s.show_airports);
  io.flag("show_bases", s.show_bases);
  io.flag("show_labels", s.show_labels);
  io.flag("sym_type", s.symbols_by_type);
  io.flag("show_ground", s.show_ground);
  io.as_u8("trails", s.trails);
  io.as_u8("label_line", s.label_line);
  io.i32("alt_min", s.alt_min_ft);
  io.i32("alt_max", s.alt_max_ft);
  io.flag("mil_only", s.mil_only);
  io.flag("mil_first", s.mil_first);
  io.u16("max_ac", s.max_ac);

  io.flag("al_mil", s.al_mil);
  io.u16("al_mil_nm", s.al_mil_nm);
  // Seconds. "al_repeat" was the same thing in minutes, in 0.1.0.
  io.u16("al_rep_s", s.al_repeat_s);
  io.u8("al_rep_n", s.al_repeat_n);
  io.flag("al_quiet", s.al_quiet);
  io.flag("al_empty", s.al_empty);
  io.flag("al_emerg", s.al_emerg);

  io.flag("has_home", s.has_home);
  io.f64("home_lat", s.home_lat);
  io.f64("home_lon", s.home_lon);
  // The six places. The home keys above stay, holding the one in use, so
  // settings from before there were places still load.
  static const char* const NAME[] = {"p0_name", "p1_name", "p2_name", "p3_name", "p4_name", "p5_name"};
  static const char* const SET[] = {"p0_set", "p1_set", "p2_set", "p3_set", "p4_set", "p5_set"};
  static const char* const LAT[] = {"p0_lat", "p1_lat", "p2_lat", "p3_lat", "p4_lat", "p5_lat"};
  static const char* const LON[] = {"p0_lon", "p1_lon", "p2_lon", "p3_lon", "p4_lon", "p5_lon"};
  static const char* const FEED[] = {"p0_feed", "p1_feed", "p2_feed", "p3_feed", "p4_feed", "p5_feed"};
  for (uint8_t i = 0; i < kPlaceCount; ++i) {
    io.text(NAME[i], s.places[i].name, sizeof(s.places[i].name));
    io.flag(SET[i], s.places[i].set);
    io.f64(LAT[i], s.places[i].lat);
    io.f64(LON[i], s.places[i].lon);
    io.u8(FEED[i], s.places[i].feed);
  }
  io.u8("place", s.place);
  io.as_u8("feed", s.feed);
  io.u16("poll_s", s.poll_s);
  io.flag("routes_on", s.routes_on);
  io.flag("photos_on", s.photos_on);

  io.flag("updates_auto", s.updates_auto);
  io.text("hostname", s.hostname, sizeof(s.hostname));
  io.text("local_host", s.local_host, sizeof(s.local_host));
}

struct Reader {
  Preferences& prefs;
  void u8(const char* key, uint8_t& v) { v = prefs.getUChar(key, v); }
  void u16(const char* key, uint16_t& v) { v = prefs.getUShort(key, v); }
  void i32(const char* key, int32_t& v) { v = prefs.getInt(key, v); }
  void f64(const char* key, double& v) { v = prefs.getDouble(key, v); }
  void flag(const char* key, bool& v) { v = prefs.getBool(key, v); }
  template <typename E>
  void as_u8(const char* key, E& v) {
    v = static_cast<E>(prefs.getUChar(key, static_cast<uint8_t>(v)));
  }
  void text(const char* key, char* v, size_t size) {
    if (prefs.isKey(key)) {
      prefs.getString(key, v, size);
    }
  }
};

// NVS does not rewrite a value that has not changed, so writing every field is
// as cheap on the flash as writing the one that did.
struct Writer {
  Preferences& prefs;
  void u8(const char* key, uint8_t& v) { prefs.putUChar(key, v); }
  void u16(const char* key, uint16_t& v) { prefs.putUShort(key, v); }
  void i32(const char* key, int32_t& v) { prefs.putInt(key, v); }
  void f64(const char* key, double& v) { prefs.putDouble(key, v); }
  void flag(const char* key, bool& v) { prefs.putBool(key, v); }
  template <typename E>
  void as_u8(const char* key, E& v) {
    prefs.putUChar(key, static_cast<uint8_t>(v));
  }
  void text(const char* key, char* v, size_t /*size*/) { prefs.putString(key, v); }
};

// Whatever flash held, the rest of the firmware is handed values it can use.
void make_sane(Settings& s) {
  if (s.off_start >= 1440) {
    s.off_start = 22 * 60 + 30;
  }
  if (s.off_end >= 1440) {
    s.off_end = 7 * 60;
  }
  if (s.snd_vol > 100) {
    s.snd_vol = 100;
  }
  if (s.range_nm < kRangeSteps[0] || s.range_nm > kRangeSteps[kRangeStepCount - 1]) {
    s.range_nm = 50;
  }
  if (static_cast<uint8_t>(s.units) > 2) {
    s.units = Units::Aviation;
  }
  if (static_cast<uint8_t>(s.label_line) > 1) {
    s.label_line = LabelLine::Level;
  }
  if (static_cast<uint8_t>(s.trails) > 3) {
    s.trails = Trails::Short;
  }
  s.local_host[sizeof(s.local_host) - 1] = '\0';
  if (static_cast<uint8_t>(s.feed) > 3) {
    s.feed = FeedChoice::Automatic;
  }
  // 2 s is for the owner's own receiver. The setting is kept as it is for a
  // place that reads a public feed: FeedPlan never reads those faster than 5 s.
  if (s.poll_s < 2) {
    s.poll_s = 2;
  }
  places_make_sane(s);
  if (s.max_ac < 10) {
    s.max_ac = 200;
  }
  s.tz[sizeof(s.tz) - 1] = '\0';
  s.hostname[sizeof(s.hostname) - 1] = '\0';
  if (s.hostname[0] == '\0') {
    snprintf(s.hostname, sizeof(s.hostname), "skyradar");
  }
}

void publish() {
  xSemaphoreTake(s_lock, portMAX_DELAY);
  s_published = s_settings;
  xSemaphoreGive(s_lock);
}

}  // namespace

void settings_begin() {
  s_lock = xSemaphoreCreateMutex();
  Preferences prefs;
  // Read-write so the namespace exists on a new panel; nothing is written here.
  if (prefs.begin(NAMESPACE, false)) {
    Reader reader{prefs};
    each_field(reader, s_settings);
    prefs.end();
  } else {
    Serial.println("[settings] NVS would not open; running on the defaults");
  }
  // A place with no position has no feed of its own yet: Automatic, until it
  // is given one. Only here, at start, so a feed picked before the position
  // is typed is not taken away again.
  for (Place& place : s_settings.places) {
    if (!place.set) {
      place.feed = static_cast<uint8_t>(FeedChoice::Automatic);
    }
  }
  make_sane(s_settings);
  publish();
  Serial.printf("[settings] home %s, range %u nm, feed %u, every %u s, military alert %s within %u nm\n",
                s_settings.has_home ? "set" : "not set", s_settings.range_nm,
                static_cast<unsigned>(s_settings.feed), s_settings.poll_s,
                s_settings.al_mil ? "on" : "off", s_settings.al_mil_nm);
}

const Settings& settings_get() {
  return s_settings;
}

Settings& settings_edit() {
  return s_settings;
}

void settings_changed() {
  make_sane(s_settings);
  publish();
  s_dirty = true;
  s_dirty_ms = millis();
}

void settings_flush() {
  if (!s_dirty) {
    return;
  }
  s_dirty = false;
  Preferences prefs;
  if (!prefs.begin(NAMESPACE, false)) {
    Serial.println("[settings] NVS would not open; the change is not saved");
    return;
  }
  Writer writer{prefs};
  each_field(writer, s_settings);
  prefs.end();
  Serial.println("[settings] saved");
}

void settings_loop() {
  if (s_dirty && millis() - s_dirty_ms >= SAVE_AFTER_MS) {
    settings_flush();
  }
}

Settings settings_snapshot() {
  xSemaphoreTake(s_lock, portMAX_DELAY);
  const Settings copy = s_published;
  xSemaphoreGive(s_lock);
  return copy;
}

bool settings_clean_hostname(const char* typed, char* out, size_t size) {
  size_t n = 0;
  for (; typed != nullptr && *typed != '\0' && n + 1 < size; ++typed) {
    const unsigned char c = static_cast<unsigned char>(*typed);
    if (isalnum(c)) {
      out[n++] = static_cast<char>(tolower(c));
    } else if ((c == '-' || c == ' ' || c == '_') && n > 0 && out[n - 1] != '-') {
      out[n++] = '-';
    }
  }
  while (n > 0 && out[n - 1] == '-') {
    --n;
  }
  out[n] = '\0';
  return n >= 2;
}
