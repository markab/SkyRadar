// The pages that are SkyRadar's own: Radar (what the scope shows), Alerts
// (military aircraft and emergency squawks) and Data (where home is, which feed
// is read and how often).
//
// All three edit one copy of the settings and hand the whole of it back through
// SheetActions::set_settings whenever something changes. There is no Save.

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/feed_plan.h"
#include "core/timezones.h"
#include "settings_sheet_internal.h"

namespace sheet_kit {

namespace {

// The panel holds 512 at once, so 500 is as many as there are to show.
constexpr uint32_t MAX_AIRCRAFT_STEPS[] = {25, 50, 100, 150, 200, 300, 500};
// 0 at the end of the alert range is "anywhere on the radar".
constexpr uint32_t ALERT_NM_STEPS[] = {5, 10, 15, 25, 50, 100, 0};
constexpr uint16_t REPEAT_S[] = {0, 15, 30, 60, 300};
// How many times an alert repeats; 0 at the end is for as long as it stays.
constexpr uint8_t REPEAT_N[] = {1, 2, 3, 5, 0};
constexpr uint32_t POLL_STEPS[] = {2, 3, 5, 10, 15, 30, 60};
// A floor of 0 is the ground; a ceiling of 0 is no limit.
constexpr int32_t ALT_STEPS[] = {0, 1000, 2000, 5000, 10000, 18000, 25000, 30000, 40000};
constexpr int ALT_STEP_COUNT = sizeof(ALT_STEPS) / sizeof(ALT_STEPS[0]);

template <size_t N>
constexpr int32_t last_index(const uint32_t (&)[N]) {
  return static_cast<int32_t>(N) - 1;
}

Settings s_cfg;
bool s_built = false;

// Radar.
lv_obj_t* s_range = nullptr;
lv_obj_t* s_range_value = nullptr;
lv_obj_t* s_units = nullptr;
lv_obj_t* s_follow_view = nullptr;
lv_obj_t* s_trails = nullptr;
lv_obj_t* s_label_line = nullptr;
lv_obj_t* s_alt_min = nullptr;
lv_obj_t* s_alt_max = nullptr;
lv_obj_t* s_max_ac = nullptr;
lv_obj_t* s_max_ac_value = nullptr;
lv_obj_t* s_show_rings = nullptr;
lv_obj_t* s_map = nullptr;
lv_obj_t* s_show_rain = nullptr;
lv_obj_t* s_show_airports = nullptr;
lv_obj_t* s_show_bases = nullptr;
lv_obj_t* s_show_labels = nullptr;
lv_obj_t* s_symbols = nullptr;
lv_obj_t* s_show_ground = nullptr;
lv_obj_t* s_mil_only = nullptr;
lv_obj_t* s_mil_first = nullptr;

// Alerts.
lv_obj_t* s_al_mil = nullptr;
lv_obj_t* s_al_nm = nullptr;
lv_obj_t* s_al_nm_value = nullptr;
lv_obj_t* s_al_repeat = nullptr;
lv_obj_t* s_al_times = nullptr;
lv_obj_t* s_al_quiet = nullptr;
lv_obj_t* s_al_empty = nullptr;
lv_obj_t* s_al_emerg = nullptr;

// Data.
lv_obj_t* s_lat_value = nullptr;
lv_obj_t* s_lon_value = nullptr;
lv_obj_t* s_feed = nullptr;
// A coordinate typed for a place that does not yet have both.
bool s_lat_typed = false;
bool s_lon_typed = false;
lv_obj_t* s_places = nullptr;
lv_obj_t* s_place_name = nullptr;
// The selector's map: LVGL keeps the pointers, so the text has to stay put.
char s_place_text[kPlaceCount][12] = {};
// Two rows of three.
const char* s_place_map[kPlaceCount + 2] = {s_place_text[0], s_place_text[1], s_place_text[2], "\n",
                                            s_place_text[3], s_place_text[4], s_place_text[5], ""};
lv_obj_t* s_place_clear = nullptr;
lv_obj_t* s_receiver = nullptr;
lv_obj_t* s_receiver_row = nullptr;
lv_obj_t* s_feed_hint = nullptr;
lv_obj_t* s_poll = nullptr;
lv_obj_t* s_poll_value = nullptr;
lv_obj_t* s_last_read = nullptr;
lv_obj_t* s_failures = nullptr;
lv_obj_t* s_routes = nullptr;
lv_obj_t* s_photos = nullptr;
lv_obj_t* s_tz_value = nullptr;

// A switch and the setting it holds.
struct Flag {
  lv_obj_t** toggle;
  bool Settings::* field;
};
const Flag FLAGS[] = {
    {&s_show_rings, &Settings::show_rings},     {&s_show_rain, &Settings::show_rain},
    {&s_show_airports, &Settings::show_airports}, {&s_show_bases, &Settings::show_bases},
    {&s_symbols, &Settings::symbols_by_type},
    {&s_show_labels, &Settings::show_labels},   {&s_show_ground, &Settings::show_ground},
    {&s_mil_only, &Settings::mil_only},         {&s_mil_first, &Settings::mil_first},
    {&s_al_mil, &Settings::al_mil},
    {&s_al_quiet, &Settings::al_quiet},
    {&s_al_empty, &Settings::al_empty},
    {&s_al_emerg, &Settings::al_emerg},         {&s_routes, &Settings::routes_on},
    {&s_photos, &Settings::photos_on},
};

void save() {
  // The coordinates on the page are those of the place in use.
  places_store(s_cfg);
  if (sheet_actions().set_settings != nullptr) {
    sheet_actions().set_settings(s_cfg);
  }
}

int range_step(uint16_t nm) {
  int best = 0;
  for (int i = 0; i < kRangeStepCount; ++i) {
    if (kRangeSteps[i] <= nm) {
      best = i;
    }
  }
  return best;
}

int alert_step(uint16_t nm) {
  if (nm == 0) {
    return last_index(ALERT_NM_STEPS);
  }
  int best = 0;
  for (int i = 0; i < last_index(ALERT_NM_STEPS); ++i) {
    if (ALERT_NM_STEPS[i] <= nm) {
      best = i;
    }
  }
  return best;
}

int alt_step(int32_t feet) {
  int best = 0;
  for (int i = 0; i < ALT_STEP_COUNT; ++i) {
    if (ALT_STEPS[i] <= feet) {
      best = i;
    }
  }
  return best;
}

void format_altitude(char* out, size_t size, int32_t feet, const char* zero) {
  if (feet <= 0) {
    snprintf(out, size, "%s", zero);
  } else {
    snprintf(out, size, "%d,000 ft", static_cast<int>(feet / 1000));
  }
}

void format_coordinate(char* out, size_t size, double value, char positive, char negative) {
  const double size_of = value < 0 ? -value : value;
  snprintf(out, size, "%.4f\xC2\xB0 %c", size_of, value < 0 ? negative : positive);
}

void set_slider(lv_obj_t* slider, int32_t value) {
  if (!lv_obj_has_state(slider, LV_STATE_PRESSED)) {
    lv_slider_set_value(slider, value, LV_ANIM_OFF);
  }
}

void refresh() {
  if (!s_built) {
    return;
  }
  char value[32];

  const int range = range_step(s_cfg.range_nm);
  set_slider(s_range, range);
  snprintf(value, sizeof(value), "%u nm", static_cast<unsigned>(kRangeSteps[range]));
  lv_label_set_text(s_range_value, value);
  lv_btnmatrix_set_btn_ctrl(s_units, static_cast<uint16_t>(s_cfg.units), LV_BTNMATRIX_CTRL_CHECKED);
  lv_btnmatrix_set_btn_ctrl(s_follow_view, s_cfg.follow_route ? 1 : 0, LV_BTNMATRIX_CTRL_CHECKED);
  lv_btnmatrix_set_btn_ctrl(s_map, !s_cfg.show_coast ? 0 : s_cfg.map_fill ? 2 : 1,
                            LV_BTNMATRIX_CTRL_CHECKED);
  lv_btnmatrix_set_btn_ctrl(s_trails, static_cast<uint16_t>(s_cfg.trails),
                            LV_BTNMATRIX_CTRL_CHECKED);
  lv_btnmatrix_set_btn_ctrl(s_label_line, static_cast<uint16_t>(s_cfg.label_line),
                            LV_BTNMATRIX_CTRL_CHECKED);
  format_altitude(value, sizeof(value), s_cfg.alt_min_ft, "Ground");
  lv_label_set_text(s_alt_min, value);
  format_altitude(value, sizeof(value), s_cfg.alt_max_ft, "No limit");
  lv_label_set_text(s_alt_max, value);
  // 0 was "No limit" for the few days the slider offered it: the top step.
  const int most = s_cfg.max_ac == 0 ? last_index(MAX_AIRCRAFT_STEPS)
                                     : nearest_step(MAX_AIRCRAFT_STEPS, s_cfg.max_ac);
  set_slider(s_max_ac, most);
  snprintf(value, sizeof(value), "%u", static_cast<unsigned>(MAX_AIRCRAFT_STEPS[most]));
  lv_label_set_text(s_max_ac_value, value);

  for (const Flag& flag : FLAGS) {
    set_checked(*flag.toggle, s_cfg.*flag.field);
  }

  const int within = alert_step(s_cfg.al_mil_nm);
  set_slider(s_al_nm, within);
  if (ALERT_NM_STEPS[within] == 0) {
    snprintf(value, sizeof(value), "Anywhere");
  } else {
    snprintf(value, sizeof(value), "%u nm", static_cast<unsigned>(ALERT_NM_STEPS[within]));
  }
  lv_label_set_text(s_al_nm_value, value);
  uint16_t repeat = 0;
  for (uint16_t i = 0; i < 5; ++i) {
    if (REPEAT_S[i] <= s_cfg.al_repeat_s) {
      repeat = i;
    }
  }
  lv_btnmatrix_set_btn_ctrl(s_al_repeat, repeat, LV_BTNMATRIX_CTRL_CHECKED);
  set_disabled(s_al_nm, !s_cfg.al_mil);
  set_disabled(s_al_repeat, !s_cfg.al_mil);
  uint16_t times = 2;
  for (uint16_t i = 0; i < 5; ++i) {
    if (REPEAT_N[i] == s_cfg.al_repeat_n) {
      times = i;
    }
  }
  lv_btnmatrix_set_btn_ctrl(s_al_times, times, LV_BTNMATRIX_CTRL_CHECKED);
  set_disabled(s_al_times, !s_cfg.al_mil || s_cfg.al_repeat_s == 0);
  // With neither alert on there is nothing to wake for.
  set_disabled(s_al_quiet, !s_cfg.al_mil && !s_cfg.al_emerg);
  set_disabled(s_al_empty, !s_cfg.al_mil && !s_cfg.al_emerg);

  for (uint8_t i = 0; i < kPlaceCount; ++i) {
    snprintf(s_place_text[i], sizeof(s_place_text[i]), "%s", place_label(s_cfg, i));
  }
  lv_btnmatrix_set_map(s_places, s_place_map);
  lv_btnmatrix_set_btn_ctrl_all(s_places, LV_BTNMATRIX_CTRL_CHECKABLE);
  lv_btnmatrix_set_btn_ctrl(s_places, s_cfg.place, LV_BTNMATRIX_CTRL_CHECKED);
  const char* place_name = s_cfg.places[s_cfg.place].name;
  lv_label_set_text(s_place_name, place_name[0] != '\0' ? place_name : "Tap to set");
  // Nothing to clear in a place with neither a name nor a position.
  set_disabled(s_place_clear, place_name[0] == '\0' && !s_cfg.has_home && !s_lat_typed && !s_lon_typed);
  // Each shows as soon as it is typed, though the place is not one until
  // both are there.
  if (s_cfg.has_home || s_lat_typed) {
    format_coordinate(value, sizeof(value), s_cfg.home_lat, 'N', 'S');
    lv_label_set_text(s_lat_value, value);
  } else {
    lv_label_set_text(s_lat_value, "Tap to set");
  }
  if (s_cfg.has_home || s_lon_typed) {
    format_coordinate(value, sizeof(value), s_cfg.home_lon, 'E', 'W');
    lv_label_set_text(s_lon_value, value);
  } else {
    lv_label_set_text(s_lon_value, "Tap to set");
  }
  lv_btnmatrix_set_btn_ctrl(s_feed, static_cast<uint16_t>(s_cfg.feed), LV_BTNMATRIX_CTRL_CHECKED);
  const bool local = s_cfg.feed == FeedChoice::Local;
  set_hidden(s_receiver_row, !local);
  lv_label_set_text(s_receiver, s_cfg.local_host[0] != '\0' ? s_cfg.local_host : "Tap to set");
  lv_label_set_text(s_feed_hint,
                    local ? "adsb.fi stands in when it does not answer."
                    : s_cfg.feed == FeedChoice::Airplanes
                          ? "airplanes.live alone is read. Automatic uses it when adsb.fi cannot be reached."
                          : s_cfg.feed == FeedChoice::AdsbFi
                              ? "adsb.fi alone is read. Automatic moves to airplanes.live when it cannot be reached."
                              : "Automatic reads adsb.fi and moves to airplanes.live when it cannot be reached.");
  // What is set is kept for a place with a receiver; a public feed is shown,
  // and read, no faster than 5 s.
  const int poll = nearest_step(POLL_STEPS, !local && s_cfg.poll_s < 5 ? 5 : s_cfg.poll_s);
  set_slider(s_poll, poll);
  format_step(value, sizeof(value), POLL_STEPS[poll]);
  lv_label_set_text(s_poll_value, value);
  lv_label_set_text(s_tz_value, kTimeZones[timezone_index(s_cfg.tz)].label);
}

// ----------------------------------------------------------------- handlers ---

void on_flag(lv_event_t* event) {
  const auto* flag = static_cast<const Flag*>(lv_event_get_user_data(event));
  s_cfg.*flag->field = lv_obj_has_state(*flag->toggle, LV_STATE_CHECKED);
  save();
  refresh();
}

void on_range(lv_event_t* event) {
  s_cfg.range_nm = kRangeSteps[lv_slider_get_value(s_range)];
  if (lv_event_get_code(event) == LV_EVENT_RELEASED) {
    save();
  }
  refresh();
}

void on_max_ac(lv_event_t* event) {
  s_cfg.max_ac = static_cast<uint16_t>(MAX_AIRCRAFT_STEPS[lv_slider_get_value(s_max_ac)]);
  if (lv_event_get_code(event) == LV_EVENT_RELEASED) {
    save();
  }
  refresh();
}

void on_alert_nm(lv_event_t* event) {
  s_cfg.al_mil_nm = static_cast<uint16_t>(ALERT_NM_STEPS[lv_slider_get_value(s_al_nm)]);
  if (lv_event_get_code(event) == LV_EVENT_RELEASED) {
    save();
  }
  refresh();
}

// The public feeds are read no more often than every 5 s; only the owner's
// own receiver may go to 2 s.
void online_least_poll() {
  if (s_cfg.feed != FeedChoice::Local && s_cfg.poll_s < 5) s_cfg.poll_s = 5;
}

void on_poll(lv_event_t* event) {
  s_cfg.poll_s = static_cast<uint16_t>(POLL_STEPS[lv_slider_get_value(s_poll)]);
  online_least_poll();
  if (lv_event_get_code(event) == LV_EVENT_RELEASED) {
    save();
  }
  refresh();
}

// The map under the aircraft: none, the coast and borders as lines, or those
// lines with the land and the sea in colour.
void on_map(lv_event_t* /*event*/) {
  const uint16_t picked = lv_btnmatrix_get_selected_btn(s_map);
  if (picked > 2) {
    return;
  }
  s_cfg.show_coast = picked != 0;
  s_cfg.show_borders = s_cfg.show_coast;
  s_cfg.map_fill = picked == 2;
  save();
}

void on_follow_view(lv_event_t* /*event*/) {
  const uint16_t picked = lv_btnmatrix_get_selected_btn(s_follow_view);
  if (picked > 1) {
    return;
  }
  s_cfg.follow_route = picked == 1;
  save();
}

void on_units(lv_event_t* /*event*/) {
  const uint16_t picked = lv_btnmatrix_get_selected_btn(s_units);
  if (picked > 2) {
    return;
  }
  s_cfg.units = static_cast<Units>(picked);
  save();
}

void on_trails(lv_event_t* /*event*/) {
  const uint16_t picked = lv_btnmatrix_get_selected_btn(s_trails);
  if (picked > 3) {
    return;
  }
  s_cfg.trails = static_cast<Trails>(picked);
  save();
}

void on_label_line(lv_event_t* /*event*/) {
  const uint16_t picked = lv_btnmatrix_get_selected_btn(s_label_line);
  if (picked > 1) {
    return;
  }
  s_cfg.label_line = static_cast<LabelLine>(picked);
  save();
}

void on_repeat(lv_event_t* /*event*/) {
  const uint16_t picked = lv_btnmatrix_get_selected_btn(s_al_repeat);
  if (picked > 4) {
    return;
  }
  s_cfg.al_repeat_s = REPEAT_S[picked];
  save();
  refresh();
}

void on_times(lv_event_t* /*event*/) {
  const uint16_t picked = lv_btnmatrix_get_selected_btn(s_al_times);
  if (picked > 4) {
    return;
  }
  s_cfg.al_repeat_n = REPEAT_N[picked];
  save();
}

// Tap, and tap again: the place in use is emptied, name and position both.
void on_place_clear(lv_event_t* /*event*/) {
  if (!confirmed(s_place_clear, "Clear?")) {
    return;
  }
  place_clear(s_cfg);
  s_lat_typed = s_lon_typed = false;
  save();
  refresh();
}

// Another of the six places: the radar moves to it at once.
void on_place(lv_event_t* /*event*/) {
  const uint16_t picked = lv_btnmatrix_get_selected_btn(s_places);
  if (picked >= kPlaceCount || picked == s_cfg.place) {
    return;
  }
  places_store(s_cfg);
  s_cfg.place = static_cast<uint8_t>(picked);
  places_apply(s_cfg);
  s_lat_typed = s_lon_typed = false;
  save();
  refresh();
}

void on_feed(lv_event_t* /*event*/) {
  const uint16_t picked = lv_btnmatrix_get_selected_btn(s_feed);
  if (picked > 3) {
    return;
  }
  s_cfg.feed = static_cast<FeedChoice>(picked);
  // Kept with the place in use: another place may read another feed.
  places_store(s_cfg);
  save();
  refresh();
  // Local with no address is no feed at all: ask for it at once.
  if (s_cfg.feed == FeedChoice::Local && s_cfg.local_host[0] == '\0') {
    settings_sheet_show_entry(SheetEntry::Receiver);
  }
}

// 0 and 1 step the floor down and up, 2 and 3 the ceiling. The two never cross:
// a floor stays below the ceiling, and the ceiling's top step is "no limit".
void on_altitude(lv_event_t* event) {
  const intptr_t which = reinterpret_cast<intptr_t>(lv_event_get_user_data(event));
  const int delta = (which % 2 == 0) ? -1 : 1;
  if (which < 2) {
    int step = alt_step(s_cfg.alt_min_ft) + delta;
    step = step < 0 ? 0 : step >= ALT_STEP_COUNT ? ALT_STEP_COUNT - 1 : step;
    if (s_cfg.alt_max_ft > 0 && ALT_STEPS[step] >= s_cfg.alt_max_ft) {
      return;
    }
    s_cfg.alt_min_ft = ALT_STEPS[step];
  } else {
    // The ceiling runs 1,000 ft ... 40,000 ft, then no limit.
    int step = s_cfg.alt_max_ft <= 0 ? ALT_STEP_COUNT : alt_step(s_cfg.alt_max_ft);
    step += delta;
    if (step < 1) {
      return;
    }
    if (step >= ALT_STEP_COUNT) {
      s_cfg.alt_max_ft = 0;
    } else if (ALT_STEPS[step] > s_cfg.alt_min_ft) {
      s_cfg.alt_max_ft = ALT_STEPS[step];
    } else {
      return;
    }
  }
  save();
  refresh();
}

void on_time_zone(lv_event_t* event) {
  const intptr_t delta = reinterpret_cast<intptr_t>(lv_event_get_user_data(event));
  const int next =
      (timezone_index(s_cfg.tz) + static_cast<int>(delta) + kTimeZoneCount) % kTimeZoneCount;
  snprintf(s_cfg.tz, sizeof(s_cfg.tz), "%s", kTimeZones[next].id);
  save();
  refresh();
}

bool save_latitude(const char* value, char* error, size_t error_size) {
  float parsed = 0;
  if (!parse_number(value, -90.0f, 90.0f, &parsed)) {
    snprintf(error, error_size, "Between -90 and 90. South is negative");
    return false;
  }
  s_cfg.home_lat = strtod(value, nullptr);
  s_lat_typed = true;
  // One alone is half a place: it is shown, and saved when the other arrives.
  if (s_lon_typed) s_cfg.has_home = true;
  if (s_cfg.has_home) {
    save();
  }
  refresh();
  return true;
}

bool save_longitude(const char* value, char* error, size_t error_size) {
  float parsed = 0;
  if (!parse_number(value, -180.0f, 180.0f, &parsed)) {
    snprintf(error, error_size, "Between -180 and 180. West is negative");
    return false;
  }
  s_cfg.home_lon = strtod(value, nullptr);
  s_lon_typed = true;
  if (s_lat_typed) s_cfg.has_home = true;
  if (s_cfg.has_home) {
    save();
  }
  refresh();
  return true;
}

void open_coordinate(bool latitude) {
  char initial[20] = "";
  if (s_cfg.has_home || (latitude ? s_lat_typed : s_lon_typed)) {
    snprintf(initial, sizeof(initial), "%.4f", latitude ? s_cfg.home_lat : s_cfg.home_lon);
  }
  keypad_open(latitude ? "LATITUDE" : "LONGITUDE", initial, KeypadMode::Signed,
              latitude ? save_latitude : save_longitude);
}

// ------------------------------------------------------------------ widgets ---

// One choice of a few, as a row of segments: the sheet's radio buttons.
lv_obj_t* segmented(lv_obj_t* parent, const char** map, lv_coord_t width, lv_event_cb_t changed) {
  lv_obj_t* control = lv_btnmatrix_create(parent);
  lv_btnmatrix_set_map(control, map);
  lv_btnmatrix_set_btn_ctrl_all(control, LV_BTNMATRIX_CTRL_CHECKABLE);
  lv_btnmatrix_set_one_checked(control, true);
  lv_obj_set_size(control, width, 50);
  lv_obj_set_style_bg_color(control, lv_color_hex(COLOUR_CONTROL), LV_PART_MAIN);
  lv_obj_set_style_bg_opa(control, LV_OPA_COVER, LV_PART_MAIN);
  lv_obj_set_style_border_width(control, 0, LV_PART_MAIN);
  lv_obj_set_style_radius(control, 14, LV_PART_MAIN);
  lv_obj_set_style_pad_all(control, 4, LV_PART_MAIN);
  lv_obj_set_style_pad_gap(control, 4, LV_PART_MAIN);
  lv_obj_set_style_opa(control, LV_OPA_40, LV_STATE_DISABLED);
  lv_obj_set_style_bg_opa(control, LV_OPA_TRANSP, LV_PART_ITEMS);
  lv_obj_set_style_shadow_width(control, 0, LV_PART_ITEMS);
  lv_obj_set_style_border_width(control, 0, LV_PART_ITEMS);
  lv_obj_set_style_radius(control, 10, LV_PART_ITEMS);
  lv_obj_set_style_text_font(control, FONT_HINT, LV_PART_ITEMS);
  lv_obj_set_style_text_color(control, lv_color_hex(PUCK_COLOUR_MUTED), LV_PART_ITEMS);
  const lv_style_selector_t checked =
      static_cast<lv_style_selector_t>(LV_PART_ITEMS) | LV_STATE_CHECKED;
  lv_obj_set_style_bg_opa(control, LV_OPA_COVER, checked);
  lv_obj_set_style_bg_color(control, lv_color_hex(COLOUR_ACCENT), checked);
  lv_obj_set_style_text_color(control, lv_color_hex(PUCK_COLOUR_TEXT), checked);
  keep_gestures(control);
  lv_obj_add_event_cb(control, changed, LV_EVENT_VALUE_CHANGED, nullptr);
  return control;
}

lv_obj_t* choice_row(lv_obj_t* parent, const char* name, const char** map, lv_coord_t width,
                     lv_event_cb_t changed) {
  lv_obj_t* line = row(parent);
  text(line, FONT_ROW, PUCK_COLOUR_TEXT, name);
  return segmented(line, map, width, changed);
}

lv_obj_t* flag_row(lv_obj_t* parent, const char* name, lv_obj_t** toggle) {
  *toggle = labelled_toggle(parent, name);
  lv_obj_set_style_opa(*toggle, LV_OPA_40, LV_STATE_DISABLED);
  for (const Flag& flag : FLAGS) {
    if (flag.toggle == toggle) {
      lv_obj_add_event_cb(*toggle, on_flag, LV_EVENT_VALUE_CHANGED, const_cast<Flag*>(&flag));
    }
  }
  return *toggle;
}

// "-  value  +". `base` and `base + 1` reach the handler as its user data.
lv_obj_t* stepper(lv_obj_t* parent, lv_coord_t value_width, lv_event_cb_t handler, intptr_t down,
                  intptr_t up) {
  lv_obj_t* line = plain(parent);
  lv_obj_set_size(line, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
  lv_obj_set_flex_flow(line, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(line, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_column(line, 6, LV_PART_MAIN);
  lv_obj_t* minus = button(line, "-", COLOUR_CONTROL, PUCK_COLOUR_TEXT);
  lv_obj_set_style_pad_hor(minus, 16, LV_PART_MAIN);
  lv_obj_set_style_pad_ver(minus, 8, LV_PART_MAIN);
  lv_obj_add_event_cb(minus, handler, LV_EVENT_CLICKED, reinterpret_cast<void*>(down));
  lv_obj_t* value = text(line, FONT_TEXT, PUCK_COLOUR_TEXT, "");
  lv_obj_set_width(value, value_width);
  lv_obj_set_style_text_align(value, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
  lv_obj_t* plus = button(line, "+", COLOUR_CONTROL, PUCK_COLOUR_TEXT);
  lv_obj_set_style_pad_hor(plus, 16, LV_PART_MAIN);
  lv_obj_set_style_pad_ver(plus, 8, LV_PART_MAIN);
  lv_obj_add_event_cb(plus, handler, LV_EVENT_CLICKED, reinterpret_cast<void*>(up));
  return value;
}

lv_obj_t* stepped_slider(lv_obj_t* parent, const char* name, int32_t max, lv_obj_t** value,
                         lv_event_cb_t changed) {
  lv_obj_t* slider = labelled_slider(parent, name, 0, max, value);
  lv_obj_set_style_opa(slider, LV_OPA_40, LV_STATE_DISABLED);
  lv_obj_add_event_cb(slider, changed, LV_EVENT_VALUE_CHANGED, nullptr);
  lv_obj_add_event_cb(slider, changed, LV_EVENT_RELEASED, nullptr);
  return slider;
}

// A slider on one line: the name, the slider, its value. The stacked kind (name
// above, slider below) needs the knob's height between them, and these pages
// have too many rows to give it: the knob sat on the name.
lv_obj_t* side_slider(lv_obj_t* parent, const char* name, int32_t max, lv_coord_t width,
                      lv_obj_t** value, lv_event_cb_t changed) {
  lv_obj_t* line = row(parent);
  lv_obj_set_style_min_height(line, 40, LV_PART_MAIN);
  text(line, FONT_ROW, PUCK_COLOUR_TEXT, name);
  lv_obj_t* right = plain(line);
  lv_obj_set_size(right, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
  lv_obj_set_flex_flow(right, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(right, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_column(right, 18, LV_PART_MAIN);
  // The knob is taller than the bar it rides on, and wider at its ends.
  lv_obj_set_style_min_height(right, 34, LV_PART_MAIN);
  lv_obj_set_style_pad_left(right, 12, LV_PART_MAIN);
  lv_obj_add_flag(right, LV_OBJ_FLAG_OVERFLOW_VISIBLE);
  lv_obj_add_flag(line, LV_OBJ_FLAG_OVERFLOW_VISIBLE);
  lv_obj_t* obj = slider(right, 0, max);
  lv_obj_set_width(obj, width);
  *value = text(right, FONT_ROW, PUCK_COLOUR_TEXT, "");
  lv_obj_set_width(*value, 92);
  lv_obj_set_style_text_align(*value, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN);
  lv_obj_set_style_opa(obj, LV_OPA_40, LV_STATE_DISABLED);
  lv_obj_add_event_cb(obj, changed, LV_EVENT_VALUE_CHANGED, nullptr);
  lv_obj_add_event_cb(obj, changed, LV_EVENT_RELEASED, nullptr);
  return obj;
}

// A row that opens the keypad: the name, and its value as a button.
lv_obj_t* coordinate_row(lv_obj_t* parent, const char* name, lv_event_cb_t tapped) {
  lv_obj_t* line = row(parent);
  text(line, FONT_ROW, PUCK_COLOUR_TEXT, name);
  lv_obj_t* field = button(line, "", COLOUR_CONTROL, PUCK_COLOUR_TEXT);
  lv_obj_set_width(field, 240);
  lv_obj_set_style_pad_ver(field, 10, LV_PART_MAIN);
  lv_obj_add_event_cb(field, tapped, LV_EVENT_CLICKED, nullptr);
  lv_obj_t* value = lv_obj_get_child(field, 0);
  lv_obj_set_style_text_font(value, FONT_ROW, LV_PART_MAIN);
  return value;
}

lv_obj_t* detail(lv_obj_t* parent, const char* name) {
  lv_obj_t* line = row(parent);
  text(line, FONT_TEXT, PUCK_COLOUR_MUTED, name);
  return text(line, FONT_TEXT, PUCK_COLOUR_TEXT, "--");
}

}  // namespace

// -------------------------------------------------------------------- pages ---

void radar_build_page(lv_obj_t* tile) {
  lv_obj_t* body = page_body(tile);

  // What the radar draws: the aircraft on the left, the map under them on the right.
  lv_obj_t* left = card(body, 560, CARD_H);
  lv_obj_set_style_pad_row(left, 10, LV_PART_MAIN);
  caption(left, "AIRCRAFT");
  flag_row(left, "Labels", &s_show_labels);
  static const char* LABEL_LINES[] = {"Flight level", "Aircraft type", ""};
  s_label_line = choice_row(left, "Labels show", LABEL_LINES, 330, on_label_line);
  flag_row(left, "Symbols by type", &s_symbols);
  static const char* TRAILS[] = {"Off", "Short", "Medium", "Long", ""};
  s_trails = choice_row(left, "Trails", TRAILS, 330, on_trails);
  flag_row(left, "On the ground", &s_show_ground);

  lv_obj_t* right = card(body, 360, CARD_H);
  lv_obj_set_style_pad_row(right, 10, LV_PART_MAIN);
  caption(right, "MAP");
  static const char* MAPS[] = {"Off", "Lines", "Colour", ""};
  s_map = choice_row(right, "Map", MAPS, 230, on_map);
  lv_obj_set_height(s_map, 40);
  flag_row(right, "Rain", &s_show_rain);
  flag_row(right, "Range rings", &s_show_rings);
  flag_row(right, "Airports", &s_show_airports);
  flag_row(right, "Military airfields", &s_show_bases);
}

void view_build_page(lv_obj_t* tile) {
  lv_obj_t* body = page_body(tile);

  // How far the radar looks and which aircraft it shows; and Follow's own view.
  lv_obj_t* left = card(body, 560, CARD_H);
  lv_obj_set_style_pad_row(left, 10, LV_PART_MAIN);
  caption(left, "SCOPE");
  s_range = side_slider(left, "Range at start", kRangeStepCount - 1, 200, &s_range_value, on_range);
  static const char* UNITS[] = {"Aviation", "Metric", "Imperial", ""};
  s_units = choice_row(left, "Units", UNITS, 330, on_units);
  divider(left);
  caption(left, "FILTERS");
  lv_obj_t* altitude = row(left);
  text(altitude, FONT_ROW, PUCK_COLOUR_TEXT, "Altitude");
  lv_obj_t* limits = plain(altitude);
  lv_obj_set_size(limits, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
  lv_obj_set_flex_flow(limits, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(limits, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_column(limits, 8, LV_PART_MAIN);
  s_alt_min = stepper(limits, 86, on_altitude, 0, 1);
  text(limits, FONT_HINT, PUCK_COLOUR_MUTED, "to");
  s_alt_max = stepper(limits, 86, on_altitude, 2, 3);
  s_max_ac = side_slider(left, "Most aircraft", last_index(MAX_AIRCRAFT_STEPS), 200,
                         &s_max_ac_value, on_max_ac);
  flag_row(left, "Military only", &s_mil_only);
  flag_row(left, "Military first in the list", &s_mil_first);

  lv_obj_t* right = card(body, 360, CARD_H);
  lv_obj_set_style_pad_row(right, 10, LV_PART_MAIN);
  caption(right, "FOLLOW");
  static const char* OPENS[] = {"Aircraft", "Route", ""};
  s_follow_view = choice_row(right, "Opens at", OPENS, 190, on_follow_view);
  lv_obj_set_height(s_follow_view, 40);
  hint(right, "Aircraft keeps the plane in the middle. Route shows the whole flight, when "
              "its route is known.");
}

// On the Display page, beside the overnight hours it sets the clock for.
void time_zone_build(lv_obj_t* parent) {
  caption(parent, "TIME ZONE");
  s_tz_value = stepper(parent, 208, on_time_zone, -1, 1);
}

void alerts_build_page(lv_obj_t* tile) {
  lv_obj_t* body = page_body(tile);

  lv_obj_t* left = card(body, 560, CARD_H);
  lv_obj_set_style_pad_row(left, 10, LV_PART_MAIN);
  caption(left, "MILITARY AIRCRAFT");
  flag_row(left, "Alert when one is near", &s_al_mil);
  s_al_nm = side_slider(left, "Within", last_index(ALERT_NM_STEPS), 280, &s_al_nm_value,
                        on_alert_nm);
  static const char* REPEAT[] = {"Once", "15 s", "30 s", "1 min", "5 min", ""};
  s_al_repeat = choice_row(left, "Repeat", REPEAT, 400, on_repeat);
  static const char* TIMES[] = {"1", "2", "3", "5", "No limit", ""};
  s_al_times = choice_row(left, "Times", TIMES, 400, on_times);
  divider(left);
  flag_row(left, "Alert in quiet hours", &s_al_quiet);
  flag_row(left, "Alert in an empty room", &s_al_empty);

  lv_obj_t* right = card(body, 360, CARD_H);
  caption(right, "EMERGENCY SQUAWK");
  flag_row(right, "Alert when seen", &s_al_emerg);
  hint(right, "Anywhere on the radar, for an aircraft squawking:");
  lv_label_set_text(detail(right, "7500"), "Hijack");
  lv_label_set_text(detail(right, "7600"), "Radio failure");
  lv_label_set_text(detail(right, "7700"), "Emergency");
}

void data_build_page(lv_obj_t* tile) {
  lv_obj_t* body = page_body(tile);

  lv_obj_t* left = card(body, 560, CARD_H);
  lv_obj_set_style_pad_row(left, 6, LV_PART_MAIN);
  caption(left, "LOCATION");
  s_places = segmented(left, s_place_map, LV_PCT(100), on_place);
  // Six buttons, each its own, not one bar cut in six.
  lv_obj_set_height(s_places, 92);
  lv_obj_set_style_bg_opa(s_places, LV_OPA_TRANSP, LV_PART_MAIN);
  lv_obj_set_style_pad_all(s_places, 0, LV_PART_MAIN);
  lv_obj_set_style_pad_gap(s_places, 8, LV_PART_MAIN);
  lv_obj_set_style_bg_opa(s_places, LV_OPA_COVER, LV_PART_ITEMS);
  lv_obj_set_style_bg_color(s_places, lv_color_hex(COLOUR_CONTROL), LV_PART_ITEMS);
  lv_obj_set_style_radius(s_places, 12, LV_PART_ITEMS);
  {
    // The name, and beside it the button that empties the place.
    lv_obj_t* line = row(left);
    text(line, FONT_ROW, PUCK_COLOUR_TEXT, "Name");
    lv_obj_t* pair = plain(line);
    lv_obj_set_size(pair, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(pair, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(pair, 8, LV_PART_MAIN);
    lv_obj_t* field = button(pair, "", COLOUR_CONTROL, PUCK_COLOUR_TEXT);
    lv_obj_set_width(field, 224);
    lv_obj_set_style_pad_ver(field, 10, LV_PART_MAIN);
    lv_obj_add_event_cb(field, [](lv_event_t*) { settings_sheet_show_entry(SheetEntry::PlaceName); },
                        LV_EVENT_CLICKED, nullptr);
    s_place_name = lv_obj_get_child(field, 0);
    lv_obj_set_style_text_font(s_place_name, FONT_TEXT, LV_PART_MAIN);
    s_place_clear = button(pair, "Clear", COLOUR_CONTROL, PUCK_COLOUR_TEXT);
    lv_obj_set_width(s_place_clear, 112);
    lv_obj_set_style_pad_ver(s_place_clear, 10, LV_PART_MAIN);
    lv_obj_set_style_text_font(lv_obj_get_child(s_place_clear, 0), FONT_TEXT, LV_PART_MAIN);
    lv_obj_add_event_cb(s_place_clear, on_place_clear, LV_EVENT_CLICKED, nullptr);
  }
  {
    // Latitude and longitude side by side, to leave room for the feed below.
    lv_obj_t* line = row(left);
    text(line, FONT_ROW, PUCK_COLOUR_TEXT, "Position");
    lv_obj_t* pair = plain(line);
    lv_obj_set_size(pair, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(pair, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(pair, 8, LV_PART_MAIN);
    for (int i = 0; i < 2; ++i) {
      lv_obj_t* field = button(pair, "", COLOUR_CONTROL, PUCK_COLOUR_TEXT);
      lv_obj_set_width(field, 168);
      lv_obj_set_style_pad_ver(field, 10, LV_PART_MAIN);
      if (i == 0) {
        lv_obj_add_event_cb(field, [](lv_event_t*) { open_coordinate(true); }, LV_EVENT_CLICKED, nullptr);
      } else {
        lv_obj_add_event_cb(field, [](lv_event_t*) { open_coordinate(false); }, LV_EVENT_CLICKED, nullptr);
      }
      lv_obj_t* value = lv_obj_get_child(field, 0);
      lv_obj_set_style_text_font(value, FONT_TEXT, LV_PART_MAIN);
      (i == 0 ? s_lat_value : s_lon_value) = value;
    }
  }
  divider(left);
  caption(left, "FEED");
  static const char* FEEDS[] = {"adsb.fi", "airplanes.live", "Automatic", "Local", ""};
  s_feed = segmented(left, FEEDS, LV_PCT(100), on_feed);
  s_receiver = coordinate_row(left, "Receiver", [](lv_event_t*) { settings_sheet_show_entry(SheetEntry::Receiver); });
  s_receiver_row = lv_obj_get_parent(lv_obj_get_parent(s_receiver));
  lv_obj_set_width(lv_obj_get_parent(s_receiver), 340);
  lv_label_set_long_mode(s_receiver, LV_LABEL_LONG_DOT);
  lv_obj_set_width(s_receiver, 310);
  lv_obj_set_style_text_align(s_receiver, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
  s_feed_hint = hint(left, "");

  lv_obj_t* column = plain(body);
  lv_obj_set_size(column, 360, CARD_H);
  lv_obj_set_flex_flow(column, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_style_pad_row(column, CARD_GAP / 2, LV_PART_MAIN);

  lv_obj_t* reading = card(column, 360, LV_SIZE_CONTENT);
  lv_obj_set_style_pad_row(reading, 8, LV_PART_MAIN);
  caption(reading, "READING");
  s_poll = stepped_slider(reading, "Refresh every", last_index(POLL_STEPS), &s_poll_value,
                          on_poll);
  s_last_read = detail(reading, "Last reading");
  s_failures = detail(reading, "Failures in a row");

  lv_obj_t* more = card(column, 360, LV_SIZE_CONTENT);
  lv_obj_set_flex_grow(more, 1);
  lv_obj_set_style_pad_row(more, 6, LV_PART_MAIN);
  caption(more, "LOOKUPS");
  flag_row(more, "Routes", &s_routes);
  flag_row(more, "Photographs", &s_photos);

  s_built = true;
  refresh();
}

void radar_set(const Settings& settings) {
  s_cfg = settings;
  s_lat_typed = s_lon_typed = false;
  refresh();
}

const char* data_place_name() {
  return s_cfg.places[s_cfg.place].name;
}

bool data_set_place_name(const char* typed, char* error, size_t error_size) {
  while (*typed == ' ') {
    ++typed;
  }
  size_t length = strlen(typed);
  while (length > 0 && typed[length - 1] == ' ') {
    --length;
  }
  Place& place = s_cfg.places[s_cfg.place];
  if (length >= sizeof(place.name)) {
    snprintf(error, error_size, "Ten characters at most");
    return false;
  }
  memcpy(place.name, typed, length);
  place.name[length] = '\0';
  save();
  refresh();
  return true;
}

const char* data_receiver() {
  return s_cfg.local_host;
}

bool data_set_receiver(const char* typed, char* error, size_t error_size) {
  char clean[sizeof(s_cfg.local_host)];
  const char* why = "";
  if (!feed_local_clean(typed, clean, sizeof(clean), &why)) {
    snprintf(error, error_size, "%s", why);
    return false;
  }
  snprintf(s_cfg.local_host, sizeof(s_cfg.local_host), "%s", clean);
  save();
  refresh();
  return true;
}

void data_set_feed(bool ever_read, uint32_t age_s, uint32_t failures, const char* provider) {
  if (!s_built) {
    return;
  }
  char value[48];
  if (ever_read) {
    char span[24];
    format_duration(span, sizeof(span), age_s);
    // An hour or more does not leave room for the feed's name beside it.
    if (provider != nullptr && provider[0] != '\0' && age_s < 3600) {
      snprintf(value, sizeof(value), "%s ago, %s", span, provider);
    } else {
      snprintf(value, sizeof(value), "%s ago", span);
    }
  } else {
    snprintf(value, sizeof(value), "never");
  }
  lv_label_set_text(s_last_read, value);
  snprintf(value, sizeof(value), "%u", static_cast<unsigned>(failures));
  lv_label_set_text(s_failures, value);
  lv_obj_set_style_text_color(
      s_failures, lv_color_hex(failures > 0 ? PUCK_COLOUR_WARN : PUCK_COLOUR_TEXT), LV_PART_MAIN);
}

void data_open_latitude() {
  open_coordinate(true);
}

}  // namespace sheet_kit
