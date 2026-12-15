#include "sheet_bridge.h"

namespace {

Settings* s_settings = nullptr;
SheetBridgeHost s_host;

void changed() {
  if (s_host.settings_changed != nullptr) {
    s_host.settings_changed();
  }
}

void on_preview_brightness(uint8_t level) {
  if (s_host.preview_brightness != nullptr) {
    s_host.preview_brightness(level);
  }
}

void on_display(const SheetDisplay& display) {
  Settings& st = *s_settings;
  st.bright = display.brightness;
  st.dim_bright = display.dim_brightness;
  st.dim_s = static_cast<uint16_t>(display.dim_after_s);
  st.off_set = display.screen_off_set;
  st.off_start = display.screen_off_start_min;
  st.off_end = display.screen_off_end_min;
  st.orient = display.flipped ? 2 : 0;
  st.pres_off_s = static_cast<uint16_t>(display.presence_off_after_s);
  changed();
}

void on_sound(const SheetSound& sound) {
  s_settings->snd_vol = sound.volume;
  s_settings->sound_mask = sound.on;
  changed();
}

void on_preview_sound(uint8_t cue) {
  if (s_host.play_cue != nullptr) {
    s_host.play_cue(cue);
  }
}

// The Radar, Alerts and Data pages hand back a whole copy. Only their own
// fields are taken from it, so a stale copy cannot undo a change made on
// another page.
void on_settings(const Settings& from) {
  Settings& st = *s_settings;
  st.range_nm = from.range_nm;
  st.units = from.units;
  st.trails = from.trails;
  st.label_line = from.label_line;
  st.alt_min_ft = from.alt_min_ft;
  st.alt_max_ft = from.alt_max_ft;
  st.max_ac = from.max_ac;
  st.show_rings = from.show_rings;
  st.show_coast = from.show_coast;
  st.show_borders = from.show_borders;
  st.map_fill = from.map_fill;
  st.show_rain = from.show_rain;
  st.follow_route = from.follow_route;
  st.show_airports = from.show_airports;
  st.show_bases = from.show_bases;
  st.show_labels = from.show_labels;
  st.symbols_by_type = from.symbols_by_type;
  st.show_ground = from.show_ground;
  st.mil_only = from.mil_only;
  st.al_mil = from.al_mil;
  st.al_mil_nm = from.al_mil_nm;
  st.al_repeat_s = from.al_repeat_s;
  st.al_repeat_n = from.al_repeat_n;
  st.al_wake = from.al_wake;
  st.al_quiet = from.al_quiet;
  st.al_empty = from.al_empty;
  st.al_emerg = from.al_emerg;
  st.has_home = from.has_home;
  st.home_lat = from.home_lat;
  st.home_lon = from.home_lon;
  for (uint8_t i = 0; i < kPlaceCount; ++i) {
    st.places[i] = from.places[i];
  }
  st.place = from.place;
  st.feed = from.feed;
  st.poll_s = from.poll_s;
  for (size_t i = 0; i < sizeof(st.local_host); ++i) {
    st.local_host[i] = from.local_host[i];
  }
  st.routes_on = from.routes_on;
  st.photos_on = from.photos_on;
  for (size_t i = 0; i < sizeof(st.tz); ++i) {
    st.tz[i] = from.tz[i];
  }
  changed();
}

}  // namespace

void sheet_bridge_begin(Settings* settings, const SheetBridgeHost& host, SheetActions* actions) {
  s_settings = settings;
  s_host = host;
  actions->preview_brightness = on_preview_brightness;
  actions->set_display = on_display;
  actions->set_sound = on_sound;
  actions->preview_sound = on_preview_sound;
  actions->set_settings = on_settings;
}

void sheet_bridge_push() {
  const Settings& st = *s_settings;
  SheetDisplay display;
  display.brightness = st.bright;
  display.dim_brightness = st.dim_bright;
  display.dim_after_s = st.dim_s;
  display.screen_off_set = st.off_set;
  display.screen_off_start_min = st.off_start;
  display.screen_off_end_min = st.off_end;
  display.flipped = st.orient == 2;
  display.presence_off_after_s = st.pres_off_s;
  settings_sheet_set_display(display);

  SheetSound sound;
  sound.volume = st.snd_vol;
  sound.on = st.sound_mask;
  settings_sheet_set_sound(sound);

  settings_sheet_set_settings(st);
}
