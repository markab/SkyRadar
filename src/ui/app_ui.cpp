#include "app_ui.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <vector>

#include "core/format.h"
#include "radar_view.h"
#include "theme.h"

namespace {

using theme::kPanelW;
using theme::kPanelX;

enum class Mode : uint8_t { List, Detail, Tracking, Follow };

AircraftStore* s_store = nullptr;
Settings* s_settings = nullptr;
void refresh_place_button();
AlertEngine* s_alerts = nullptr;
const AppHost* s_host = nullptr;

Mode s_mode = Mode::List;
uint32_t s_focus = 0;            // the selected or tracked aircraft
bool s_auto_range = false;
uint16_t s_track_range = 0;      // the range auto-range has chosen
uint32_t s_now = 0;
uint32_t s_last_radar_ms = 0, s_last_panel_ms = 0;
uint32_t s_seen_generation = 0xFFFFFFFF;
uint32_t s_track_start_ms = 0;

// The flight being followed across the map, and how much of the map shows.
FlightFollow s_follow;
// Rain radar: what is held, and what was last asked for.
RainMap s_rain;
uint32_t s_rain_serial = 0;
RainPlan s_rain_asked;
uint32_t s_rain_asked_ms = 0;
bool s_rain_asked_any = false;
lv_obj_t* s_rain_note = nullptr;
// The details of the flight being followed are open over its page.
bool s_follow_detail = false;
constexpr uint16_t kMapSteps[] = {25, 50, 100, 250, 500, 1000, 2500};
constexpr int kMapStepCount = sizeof(kMapSteps) / sizeof(kMapSteps[0]);
uint16_t s_map_range = 500;
// Follow's two views: the aircraft in the middle, or the whole route held
// still with the aircraft moving along it.
bool s_route_view = false;
geo::LatLon s_route_centre{0, 0};
uint16_t s_route_range = 0;
char s_typed[9] = "";
FeedStatus s_feed;
int s_clock_h = -1, s_clock_m = 0;

// A note that shows for a few seconds ("BAW117 has left coverage").
char s_note[64] = "";
uint32_t s_note_until = 0;

// Lookups the host has answered, newest last.
struct CachedLookup {
  uint32_t hex;
  LookupInfo info;
};
std::vector<CachedLookup> s_lookups;

// ---- objects
lv_obj_t* s_feed_dot;
lv_obj_t* s_feed_label;
lv_obj_t* s_scope_note;
lv_obj_t* s_range_label;
lv_obj_t* s_range_caption;
lv_obj_t* s_banner;
lv_obj_t* s_banner_label;
lv_obj_t* s_splash = nullptr;
uint32_t s_splash_since = 0;
constexpr uint32_t kSplashMs = 2500;
lv_obj_t* s_handle;
lv_obj_t* s_clock;

lv_obj_t* s_list_page;
lv_obj_t* s_list_title;
lv_obj_t* s_list_sub;
lv_obj_t* s_list_box;
std::vector<lv_obj_t*> s_row_objs;
std::vector<uint32_t> s_rows;    // hex per row, in display order

lv_obj_t* s_detail_page;
lv_obj_t *s_d_call, *s_d_oper, *s_d_reg, *s_d_type, *s_d_photo_text, *s_d_type_name, *s_d_route;
lv_obj_t *s_d_photo_box, *s_d_photo_img, *s_d_photo_credit;
lv_obj_t *s_link = nullptr, *s_link_qr = nullptr, *s_link_credit = nullptr;

// The photograph of the aircraft that is open. One at a time: it is fetched
// when the aircraft is opened and dropped when another is.
enum class PhotoState : uint8_t { None, Loading, Ready, Missing };
struct {
  uint32_t hex = 0;
  PhotoState state = PhotoState::None;
  PhotoImage image;
  lv_img_dsc_t dsc = {};
} s_photo;
lv_obj_t *s_d_val[6], *s_d_unit[6];

lv_obj_t* s_track_page;
lv_obj_t *s_t_call, *s_t_sub, *s_t_route, *s_t_stats, *s_t_chart, *s_t_switch;
lv_obj_t *s_t_val[6], *s_t_unit[6];

lv_obj_t* s_follow_page;
lv_obj_t *s_f_call, *s_f_pill, *s_f_pill_text, *s_f_sub, *s_f_route, *s_f_live, *s_f_message;
lv_obj_t *s_f_stats, *s_f_bar, *s_f_fill, *s_f_from, *s_f_to, *s_f_status, *s_f_again, *s_f_details;
lv_obj_t *s_d_track, *s_d_follow;
lv_obj_t *s_f_val[6], *s_f_unit[6];
lv_obj_t *s_search, *s_search_text, *s_search_hint;
lv_obj_t* s_d_going;
lv_obj_t *s_f_more, *s_f_stop_text, *s_f_stop, *s_f_view;

// ---------------------------------------------------------------- helpers ---

lv_obj_t* plain(lv_obj_t* parent, lv_coord_t x, lv_coord_t y, lv_coord_t w, lv_coord_t h) {
  lv_obj_t* obj = lv_obj_create(parent);
  lv_obj_remove_style_all(obj);
  lv_obj_set_pos(obj, x, y);
  lv_obj_set_size(obj, w, h);
  lv_obj_clear_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
  return obj;
}

lv_obj_t* text(lv_obj_t* parent, lv_coord_t x, lv_coord_t y, int px, uint32_t rgb, const char* value = "") {
  lv_obj_t* label = lv_label_create(parent);
  lv_obj_set_style_text_font(label, theme::font(px), 0);
  lv_obj_set_style_text_color(label, theme::colour(rgb), 0);
  lv_obj_set_pos(label, x, y);
  lv_label_set_text(label, value);
  return label;
}

// Right-aligned: `right` is the x of the text's right edge.
lv_obj_t* text_right(lv_obj_t* parent, lv_coord_t right, lv_coord_t y, int px, uint32_t rgb, lv_coord_t width = 200) {
  lv_obj_t* label = text(parent, right - width, y, px, rgb);
  lv_obj_set_width(label, width);
  lv_label_set_long_mode(label, LV_LABEL_LONG_CLIP);
  lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_RIGHT, 0);
  return label;
}

void set_hidden(lv_obj_t* obj, bool hidden) {
  if (hidden) lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_clear_flag(obj, LV_OBJ_FLAG_HIDDEN);
}

void set_text(lv_obj_t* label, const char* value) {
  if (strcmp(lv_label_get_text(label), value) != 0) lv_label_set_text(label, value);
}

lv_obj_t* hairline(lv_obj_t* parent, lv_coord_t x, lv_coord_t y, lv_coord_t w, lv_coord_t h = 1) {
  lv_obj_t* line = plain(parent, x, y, w, h);
  lv_obj_set_style_bg_color(line, theme::colour(theme::kHairline), 0);
  lv_obj_set_style_bg_opa(line, LV_OPA_COVER, 0);
  return line;
}

lv_obj_t* button(lv_obj_t* parent, lv_coord_t x, lv_coord_t y, lv_coord_t w, lv_coord_t h,
                 const char* label, uint32_t bg, lv_event_cb_t on_click, int px = 24) {
  lv_obj_t* btn = plain(parent, x, y, w, h);
  lv_obj_set_style_bg_color(btn, theme::colour(bg), 0);
  lv_obj_set_style_bg_opa(btn, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_opa(btn, LV_OPA_70, LV_STATE_PRESSED);
  lv_obj_set_style_radius(btn, h >= w ? LV_RADIUS_CIRCLE : 14, 0);
  lv_obj_add_flag(btn, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(btn, on_click, LV_EVENT_CLICKED, nullptr);
  if (label && label[0]) {
    lv_obj_t* l = text(btn, 0, 0, px, theme::kText, label);
    lv_obj_center(l);
  }
  return btn;
}

void line(lv_draw_ctx_t* ctx, lv_coord_t x1, lv_coord_t y1, lv_coord_t x2, lv_coord_t y2, uint32_t rgb,
          lv_coord_t width) {
  lv_draw_line_dsc_t dsc;
  lv_draw_line_dsc_init(&dsc);
  dsc.color = theme::colour(rgb);
  dsc.width = width;
  dsc.round_start = dsc.round_end = 1;
  lv_point_t a{x1, y1}, b{x2, y2};
  lv_draw_line(ctx, &dsc, &a, &b);
}

void draw_label(lv_draw_ctx_t* ctx, lv_coord_t x, lv_coord_t y, lv_coord_t w, const char* value, int px,
                uint32_t rgb, lv_text_align_t align = LV_TEXT_ALIGN_LEFT) {
  lv_draw_label_dsc_t dsc;
  lv_draw_label_dsc_init(&dsc);
  dsc.font = theme::font(px);
  dsc.color = theme::colour(rgb);
  dsc.align = align;
  lv_area_t area{x, y, static_cast<lv_coord_t>(x + w - 1), static_cast<lv_coord_t>(y + px + 8)};
  lv_draw_label(ctx, &dsc, &area, value, nullptr);
}

// A round button's minus, plus or back mark, drawn so no icon font is needed.
void icon_draw(lv_event_t* e) {
  lv_obj_t* obj = lv_event_get_target(e);
  lv_draw_ctx_t* ctx = lv_event_get_draw_ctx(e);
  const char kind = static_cast<char>(reinterpret_cast<intptr_t>(lv_event_get_user_data(e)));
  const lv_coord_t cx = (obj->coords.x1 + obj->coords.x2) / 2, cy = (obj->coords.y1 + obj->coords.y2) / 2;
  if (kind == '-' || kind == '+') line(ctx, cx - 11, cy, cx + 11, cy, theme::kText, 3);
  if (kind == '+') line(ctx, cx, cy - 11, cx, cy + 11, theme::kText, 3);
  if (kind == '<') {
    line(ctx, cx + 4, cy - 9, cx - 5, cy, theme::kText, 3);
    line(ctx, cx - 5, cy, cx + 4, cy + 9, theme::kText, 3);
  }
}

lv_obj_t* round_button(lv_obj_t* parent, lv_coord_t x, lv_coord_t y, char kind, lv_event_cb_t on_click) {
  lv_obj_t* btn = button(parent, x, y, 56, 56, "", 0x2C2C2E, on_click);
  lv_obj_add_event_cb(btn, icon_draw, LV_EVENT_DRAW_MAIN, reinterpret_cast<void*>(static_cast<intptr_t>(kind)));
  // A fingertip is bigger than 56 px of this glass.
  lv_obj_set_ext_click_area(btn, 8);
  return btn;
}

const LookupInfo* lookup_for(uint32_t hex) {
  for (const CachedLookup& c : s_lookups)
    if (c.hex == hex) return &c.info;
  return nullptr;
}

bool route_known() { return s_follow.has_aircraft() && s_follow.has_from() && s_follow.has_to(); }
bool route_shown() { return s_mode == Mode::Follow && s_route_view && route_known(); }

void route_frame() {
  follow_route_frame(s_follow.from(), s_follow.to(), s_follow.position_at(s_now), &s_route_centre, &s_route_range);
}

uint16_t shown_range() {
  if (route_shown()) return s_route_range;
  if (s_mode == Mode::Follow && s_follow.has_aircraft()) return s_map_range;
  return (s_mode == Mode::Tracking && s_auto_range && s_track_range) ? s_track_range : s_settings->range_nm;
}

bool passes_filters(const Aircraft& ac) {
  const Settings& st = *s_settings;
  if (ac.hex == s_focus || ac.emergency() || s_alerts->is_active(ac.hex)) return true;
  if (!st.show_ground && ac.on_ground) return false;
  if (st.mil_only && !ac.military) return false;
  if (st.alt_min_ft > 0 && !ac.on_ground && ac.alt_ft < st.alt_min_ft) return false;
  if (st.alt_max_ft > 0 && ac.alt_ft > st.alt_max_ft) return false;
  return true;
}

// Takes a letter off the end of a place name, leaving a full stop to say so:
// "Frankfurt am Main" becomes "Frankfurt am M.", then "Frankfurt am.".
void shorten_name(char* name) {
  size_t n = strlen(name);
  if (n > 0 && name[n - 1] == '.') --n;
  if (n > 0) --n;
  while (n > 0 && name[n - 1] == ' ') --n;
  name[n] = '\0';
  if (n > 0) strcat(name, ".");
}

// "LHR London - JFK New York". The place names are shortened, the longer one
// first, until the line fits the 376 px the panel has for it: both airport
// codes always show.
void describe_route(const LookupInfo* info, bool with_names, char* out, size_t size) {
  out[0] = '\0';
  if (!info || info->state != LookupInfo::kReady || !info->from_code[0] || !info->to_code[0]) return;
  if (!with_names) {
    snprintf(out, size, "%s \xE2\x80\x93 %s", info->from_code, info->to_code);
    return;
  }
  char from[sizeof info->from_name + 2], to[sizeof info->to_name + 2];
  snprintf(from, sizeof from, "%s", info->from_name);
  snprintf(to, sizeof to, "%s", info->to_name);
  for (;;) {
    snprintf(out, size, "%s #8E8E93 %s#  \xE2\x80\x93  %s #8E8E93 %s#", info->from_code, from, info->to_code, to);
    lv_point_t extent;
    lv_txt_get_size(&extent, out, theme::font(20), 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_RECOLOR);
    if (extent.x <= 372 || (!from[0] && !to[0])) return;
    shorten_name(strlen(from) >= strlen(to) ? from : to);
  }
}

// -------------------------------------------------------------- list rows ---

constexpr lv_coord_t kRowH = 64;

void row_draw(lv_event_t* e) {
  lv_obj_t* obj = lv_event_get_target(e);
  lv_draw_ctx_t* ctx = lv_event_get_draw_ctx(e);
  const size_t index = reinterpret_cast<uintptr_t>(lv_event_get_user_data(e));
  if (index >= s_rows.size()) return;
  const Aircraft* ac = s_store->find(s_rows[index]);
  if (!ac) return;
  const Units units = s_settings->units;
  const lv_coord_t x = obj->coords.x1, y = obj->coords.y1;
  const bool alert = s_alerts->is_active(ac->hex);

  if (alert) {
    lv_draw_rect_dsc_t bg;
    lv_draw_rect_dsc_init(&bg);
    bg.bg_color = theme::colour(theme::kBannerRed);
    lv_area_t area{x, y, static_cast<lv_coord_t>(x + kPanelW - 1), static_cast<lv_coord_t>(y + kRowH - 2)};
    lv_draw_rect(ctx, &bg, &area);
  }
  line(ctx, x, y + kRowH - 1, x + kPanelW, y + kRowH - 1, theme::kHairline, 1);

  radar_draw_glyph(ctx, x + 26, y + 31, *ac, 0.9f);

  const uint32_t name_rgb = ac->emergency() || (alert && ac->military) ? theme::kAlarm : theme::kText;
  draw_label(ctx, x + 50, y + 7, 150, ac->label(), 24, name_rgb);
  if (ac->military) {
    lv_point_t size;
    lv_txt_get_size(&size, ac->label(), theme::font(24), 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    lv_draw_rect_dsc_t tag;
    lv_draw_rect_dsc_init(&tag);
    tag.bg_color = theme::colour(theme::kMilitary);
    tag.radius = 5;
    lv_area_t area{static_cast<lv_coord_t>(x + 58 + size.x), static_cast<lv_coord_t>(y + 12),
                   static_cast<lv_coord_t>(x + 96 + size.x), static_cast<lv_coord_t>(y + 30)};
    lv_draw_rect(ctx, &tag, &area);
    draw_label(ctx, area.x1 + 5, area.y1 + 1, 40, "MIL", 14, 0x000000);
  } else if (ac->emergency()) {
    // The squawk itself, where the military tag would be.
    char code[8];
    snprintf(code, sizeof code, "%04u", ac->squawk);
    lv_point_t size;
    lv_txt_get_size(&size, ac->label(), theme::font(24), 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    lv_draw_rect_dsc_t tag;
    lv_draw_rect_dsc_init(&tag);
    tag.bg_color = theme::colour(theme::kAlarm);
    tag.radius = 5;
    lv_area_t area{static_cast<lv_coord_t>(x + 58 + size.x), static_cast<lv_coord_t>(y + 12),
                   static_cast<lv_coord_t>(x + 102 + size.x), static_cast<lv_coord_t>(y + 30)};
    lv_draw_rect(ctx, &tag, &area);
    draw_label(ctx, area.x1 + 5, area.y1 + 1, 40, code, 14, 0x000000);
  }

  // Second line: type, then route or operator when the lookup has them.
  char sub[64];
  const LookupInfo* info = lookup_for(ac->hex);
  char route[24];
  describe_route(info, false, route, sizeof route);
  const char* type = ac->type[0] ? ac->type : "----";
  if (route[0]) snprintf(sub, sizeof sub, "%s \xC2\xB7 %s", type, route);
  else if (info && info->state == LookupInfo::kReady && info->operator_name[0])
    snprintf(sub, sizeof sub, "%s \xC2\xB7 %.22s", type, info->operator_name);
  else if (ac->reg[0]) snprintf(sub, sizeof sub, "%s \xC2\xB7 %s", type, ac->reg);
  else snprintf(sub, sizeof sub, "%s", type);
  draw_label(ctx, x + 50, y + 38, 190, sub, 14, theme::kMuted);

  // Altitude, with the climb or descent mark in its own slot so the column
  // of "ft" stays straight.
  char value[24];
  fmt::altitude(*ac, units, value, sizeof value);
  draw_label(ctx, x + 196, y + 9, 100, value, 20, theme::kText, LV_TEXT_ALIGN_RIGHT);
  if (!ac->on_ground && fabsf(ac->vs) >= 150) {
    const lv_coord_t ax = x + 306, ay = y + 21;
    const lv_coord_t d = ac->vs > 0 ? -1 : 1;
    line(ctx, ax, ay - 7 * d, ax, ay + 7 * d, theme::kMuted, 2);
    line(ctx, ax, ay + 7 * d, ax - 4, ay + 3 * d, theme::kMuted, 2);
    line(ctx, ax, ay + 7 * d, ax + 4, ay + 3 * d, theme::kMuted, 2);
  }
  if (ac->gs >= 0 && !ac->on_ground) {
    fmt::speed(ac->gs, units, value, sizeof value);
    draw_label(ctx, x + 196, y + 38, 100, value, 14, theme::kMuted, LV_TEXT_ALIGN_RIGHT);
  }

  fmt::distance(ac->dist_nm, units, value, sizeof value);
  draw_label(ctx, x + 300, y + 7, 106, value, 24, theme::kText, LV_TEXT_ALIGN_RIGHT);
  snprintf(value, sizeof value, "%s %03d\xC2\xB0", geo::compass8(ac->brg), static_cast<int>(lroundf(ac->brg)) % 360);
  draw_label(ctx, x + 300, y + 38, 106, value, 14, theme::kMuted, LV_TEXT_ALIGN_RIGHT);
}

void row_clicked(lv_event_t* e) {
  const size_t index = reinterpret_cast<uintptr_t>(lv_event_get_user_data(e));
  if (index < s_rows.size()) app_ui_select(s_rows[index]);
}

void rebuild_rows() {
  s_rows.clear();
  const uint16_t range = s_settings->range_nm;
  // Aircraft in an alert state lead the list, whatever their distance.
  for (const Aircraft& ac : s_store->all())
    if (s_alerts->is_active(ac.hex)) s_rows.push_back(ac.hex);
  // Then, if the owner wants, every military aircraft in range, nearest
  // first: they are not held back by "Most aircraft".
  const bool mil_first = s_settings->mil_first;
  if (mil_first)
    for (const Aircraft& ac : s_store->all())
      if (ac.military && ac.dist_nm <= range && passes_filters(ac) && !s_alerts->is_active(ac.hex))
        s_rows.push_back(ac.hex);
  int within = 0;
  for (const Aircraft& ac : s_store->all()) {
    if (ac.dist_nm > range || !passes_filters(ac)) continue;
    ++within;
    if (s_alerts->is_active(ac.hex) || (mil_first && ac.military)) continue;
    if (s_settings->max_ac == 0 || static_cast<int>(s_rows.size()) < s_settings->max_ac) s_rows.push_back(ac.hex);
  }
  while (s_row_objs.size() < s_rows.size()) {
    const size_t index = s_row_objs.size();
    lv_obj_t* row = plain(s_list_box, 0, static_cast<lv_coord_t>(index * kRowH), kPanelW, kRowH);
    lv_obj_add_flag(row, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_color(row, theme::colour(theme::kCard), LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(row, LV_OPA_COVER, LV_STATE_PRESSED);
    lv_obj_add_event_cb(row, row_draw, LV_EVENT_DRAW_MAIN, reinterpret_cast<void*>(index));
    lv_obj_add_event_cb(row, row_clicked, LV_EVENT_CLICKED, reinterpret_cast<void*>(index));
    s_row_objs.push_back(row);
  }
  for (size_t i = 0; i < s_row_objs.size(); ++i) {
    if (i < s_rows.size()) lv_obj_clear_flag(s_row_objs[i], LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(s_row_objs[i], LV_OBJ_FLAG_HIDDEN);
  }
  lv_obj_invalidate(s_list_box);

  // The range is beside its buttons on the scope. The line by the count is
  // only for when "Most aircraft" is leaving some of them out.
  char title[40], sub[48] = "";
  snprintf(title, sizeof title, within == 1 ? "%d aircraft" : "%d aircraft", within);
  if (!s_settings->has_home) snprintf(sub, sizeof sub, "home not set");
  else if (s_settings->max_ac != 0 && within > s_settings->max_ac)
    snprintf(sub, sizeof sub, "nearest %u shown", static_cast<unsigned>(s_settings->max_ac));
  set_text(s_list_title, title);
  set_text(s_list_sub, sub);
}

// ---------------------------------------------------------------- telemetry ---

const char* const kGridCaptions[6] = {"ALT", "SPEED", "V/S", "HEADING", "SQUAWK", "DISTANCE"};

void build_grid(lv_obj_t* page, lv_coord_t y, lv_obj_t* val[6], lv_obj_t* unit[6]) {
  for (int i = 0; i < 6; ++i) {
    const lv_coord_t x = 24 + (i % 3) * 126, row_y = y + (i / 3) * 62;
    lv_obj_t* caption = text(page, x, row_y, 14, theme::kMuted, kGridCaptions[i]);
    lv_obj_set_style_text_letter_space(caption, 1, 0);
    val[i] = text(page, x, row_y + 18, 28, theme::kText);
    unit[i] = text(page, x, row_y + 30, 14, theme::kMuted);
  }
}

void fill_grid(const Aircraft& ac, lv_obj_t* val[6], lv_obj_t* unit[6]) {
  const Units units = s_settings->units;
  char v[6][24];
  const char* u[6] = {"", "", "", "", "", ""};
  fmt::altitude_value(ac, units, v[0], sizeof v[0]);
  if (!ac.on_ground && ac.alt_ft != kAltUnknown) u[0] = fmt::altitude_unit(units);
  fmt::speed_value(ac.gs, units, v[1], sizeof v[1]);
  if (ac.gs >= 0) u[1] = fmt::speed_unit(units);
  fmt::vertical(ac.vs, units, v[2], sizeof v[2]);
  if (fabsf(ac.vs) >= 150) u[2] = fmt::vertical_unit(units);
  if (ac.track >= 0) snprintf(v[3], sizeof v[3], "%03d\xC2\xB0", static_cast<int>(lroundf(ac.track)) % 360);
  else snprintf(v[3], sizeof v[3], "--");
  fmt::squawk(ac.squawk, v[4], sizeof v[4]);
  fmt::distance_value(ac.dist_nm, units, v[5], sizeof v[5]);
  static char dist_unit[16];
  snprintf(dist_unit, sizeof dist_unit, "%s %s", fmt::distance_unit(units), geo::compass8(ac.brg));
  u[5] = dist_unit;
  for (int i = 0; i < 6; ++i) {
    set_text(val[i], v[i]);
    set_text(unit[i], u[i]);
    lv_obj_update_layout(val[i]);
    lv_obj_set_x(unit[i], lv_obj_get_x(val[i]) + lv_obj_get_width(val[i]) + 5);
    lv_obj_set_style_text_color(val[i], theme::colour(i == 4 && ac.emergency() ? theme::kAlarm : theme::kText), 0);
  }
}

void refresh_detail() {
  // A flight being followed may be far outside the radar: it is not in the store.
  const Aircraft* ac = s_follow_detail ? &s_follow.aircraft() : s_store->find(s_focus);
  if (!ac) return;
  const LookupInfo* info = lookup_for(ac->hex);
  const bool ready = info && info->state == LookupInfo::kReady;
  set_text(s_d_call, ac->label());
  set_text(s_d_oper, ready && info->operator_name[0] ? info->operator_name
                     : (info && info->state == LookupInfo::kLoading) ? "Looking up..." : "");
  set_text(s_d_reg, ac->reg);
  set_text(s_d_type, ac->type);
  set_text(s_d_type_name, ready && info->type_name[0] ? info->type_name : (ac->desc[0] ? ac->desc : ac->type));
  char route[120];
  describe_route(info, true, route, sizeof route);
  if (!route[0]) {
    if (info && info->state == LookupInfo::kLoading) snprintf(route, sizeof route, "#8E8E93 Looking up the route...#");
    else snprintf(route, sizeof route, "#8E8E93 No route known#");
  }
  set_text(s_d_route, route);
  const bool have_photo = s_photo.hex == ac->hex && s_photo.state == PhotoState::Ready && s_settings->photos_on;
  set_hidden(s_d_photo_img, !have_photo);
  set_hidden(s_d_photo_credit, !have_photo);
  set_hidden(s_d_photo_text, have_photo);
  set_text(s_d_photo_text, !s_settings->photos_on ? "Photographs are switched off"
                           : s_photo.hex == ac->hex && s_photo.state == PhotoState::Loading ? "Finding a photograph..."
                                                                                             : "No photograph");
  // The card is the size of the picture, so none of it shows beside one that
  // is narrower than the space; the full card is for the words when there is none.
  const lv_coord_t box_w = have_photo ? static_cast<lv_coord_t>(s_photo.image.width) : kPhotoBoxW;
  const lv_coord_t box_h = have_photo ? static_cast<lv_coord_t>(s_photo.image.height) : kPhotoBoxH;
  if (lv_obj_get_width(s_d_photo_box) != box_w || lv_obj_get_height(s_d_photo_box) != box_h) {
    lv_obj_set_size(s_d_photo_box, box_w, box_h);
    lv_obj_set_pos(s_d_photo_box, 24 + (kPhotoBoxW - box_w) / 2, 92 + (kPhotoBoxH - box_h) / 2);
    lv_obj_set_style_max_width(s_d_photo_credit, box_w - 16, 0);
  }
  fill_grid(*ac, s_d_val, s_d_unit);
  // Where it is going next, for an aircraft that says: the altitude dialled
  // into its autopilot, which is usually the level it has been cleared to.
  char going[64] = "";
  if (!ac->on_ground && ac->alt_ft != kAltUnknown && ac->sel_alt_ft != kAltUnknown) {
    char to[16];
    fmt::thousands(s_settings->units == Units::Metric ? lround(ac->sel_alt_ft * 0.3048 / 10.0) * 10 : ac->sel_alt_ft, to, sizeof to);
    const long gap = ac->sel_alt_ft - ac->alt_ft;
    snprintf(going, sizeof going, "#8E8E93 %s# %s %s", gap >= 300 ? "Climbing to" : gap <= -300 ? "Descending to" : "Level at",
             to, fmt::altitude_unit(s_settings->units));
  }
  set_text(s_d_going, going);
}

void refresh_tracking() {
  const Aircraft* ac = s_store->find(s_focus);
  if (!ac) return;
  const LookupInfo* info = lookup_for(ac->hex);
  const bool ready = info && info->state == LookupInfo::kReady;
  set_text(s_t_call, ac->label());
  char sub[80];
  if (ready && info->operator_name[0]) snprintf(sub, sizeof sub, "%s \xC2\xB7 %s", info->operator_name, ac->type);
  else snprintf(sub, sizeof sub, "%s%s%s", ac->reg, ac->reg[0] && ac->type[0] ? " \xC2\xB7 " : "", ac->type);
  set_text(s_t_sub, sub);
  char route[120];
  describe_route(info, true, route, sizeof route);
  if (!route[0]) snprintf(route, sizeof route, "#8E8E93 No route known#");
  set_text(s_t_route, route);
  fill_grid(*ac, s_t_val, s_t_unit);

  // How long, and how far, the track we hold covers.
  const std::vector<TrailPoint>& track = s_store->focus_track();
  double flown = 0;
  for (size_t i = 1; i < track.size(); ++i)
    flown += geo::distance_nm({track[i - 1].lat, track[i - 1].lon}, {track[i].lat, track[i].lon});
  const uint32_t minutes = track.empty() ? 0 : (s_now - track.front().ms) / 60000;
  char dist[16], stats[64];
  fmt::distance(static_cast<float>(flown), s_settings->units, dist, sizeof dist);
  snprintf(stats, sizeof stats, "%u min \xC2\xB7 %s flown", static_cast<unsigned>(minutes), dist);
  set_text(s_t_stats, stats);
  lv_obj_invalidate(s_t_chart);

  if (s_auto_range) {
    uint16_t want = kRangeSteps[kRangeStepCount - 1];
    for (int i = 0; i < kRangeStepCount; ++i)
      if (kRangeSteps[i] >= ac->dist_nm * 1.15f) { want = kRangeSteps[i]; break; }
    s_track_range = want;
  }
}

void hours_minutes(int minutes, char* out, size_t size) {
  if (minutes < 60) snprintf(out, size, "%d min", minutes);
  else snprintf(out, size, "%d h %02d min", minutes / 60, minutes % 60);
}

void refresh_follow() {
  using State = FlightFollow::State;
  const State state = s_follow.state(s_now);
  const bool have = s_follow.has_aircraft();
  const Aircraft& ac = s_follow.aircraft();
  set_hidden(s_f_live, !have);
  set_hidden(s_f_message, have);
  set_hidden(s_f_again, have || state == State::Searching);
  set_hidden(s_f_details, !have);
  set_hidden(s_f_pill, !have);
  // Three buttons when there is a route to show, two when not.
  const bool has_route = route_known();
  set_hidden(s_f_view, !has_route);
  set_text(lv_obj_get_child(s_f_view, 0), s_route_view ? "Aircraft" : "Route");
  lv_obj_set_width(s_f_stop, have && has_route ? 164 : 240);
  lv_obj_set_style_text_font(s_f_stop_text, theme::font(have && has_route ? 18 : 24), 0);
  lv_obj_set_pos(s_f_details, has_route ? 24 + 164 + 10 + 104 + 10 : 24 + 240 + 16, 464);
  lv_obj_set_width(s_f_details, has_route ? 88 : 120);
  lv_obj_set_style_text_font(lv_obj_get_child(s_f_details, 0), theme::font(has_route ? 18 : 20), 0);
  set_text(s_f_call, have ? ac.label() : s_follow.query());
  if (!have) {
    set_text(s_f_sub, "");
    set_text(s_f_route, "");
    char message[80];
    const char* more = "";
    if (state == State::Searching) {
      snprintf(message, sizeof message, "Looking for %s...", s_follow.query());
    } else if (state == State::Failed) {
      snprintf(message, sizeof message, "The feed could not be asked just now.");
      more = "Check the WiFi and try again.";
    } else {
      snprintf(message, sizeof message, "%s is not in the air, as far as the feed can hear.", s_follow.query());
      more = "It may not have left yet, be over an ocean, or fly under a different callsign from its flight "
             "number. The callsign or the registration always works.";
    }
    set_text(s_f_message, message);
    set_text(s_f_more, more);
    lv_obj_update_layout(s_f_message);
    lv_obj_set_y(s_f_more, lv_obj_get_y(s_f_message) + lv_obj_get_height(s_f_message) + 16);
    set_text(s_f_stop_text, state == State::Searching ? "Cancel" : "Back");
    return;
  }
  set_text(s_f_more, "");
  set_text(s_f_stop_text, "Stop following");

  const LookupInfo* info = lookup_for(ac.hex);
  const bool ready = info && info->state == LookupInfo::kReady;
  char sub[80];
  if (ready && info->operator_name[0]) snprintf(sub, sizeof sub, "%s \xC2\xB7 %s", info->operator_name, ac.type);
  else snprintf(sub, sizeof sub, "%s%s%s", ac.reg, ac.reg[0] && ac.type[0] ? " \xC2\xB7 " : "", ac.type);
  set_text(s_f_sub, sub);
  char route[120];
  describe_route(info, true, route, sizeof route);
  if (!route[0]) {
    if (info && info->state == LookupInfo::kLoading) snprintf(route, sizeof route, "#8E8E93 Looking up the route...#");
    else snprintf(route, sizeof route, "#8E8E93 No route known#");
  }
  set_text(s_f_route, route);
  fill_grid(ac, s_f_val, s_f_unit);

  const bool guessed = state == State::Estimated || state == State::Arrived || state == State::Lost;
  set_text(s_f_pill_text, state == State::Landed ? "LANDED" : guessed ? "ESTIMATED" : "FOLLOWING");
  lv_obj_set_style_bg_color(s_f_pill, theme::colour(state == State::Landed ? theme::kControl
                                                    : guessed ? theme::kWarning : theme::kAccent), 0);
  lv_obj_set_style_text_color(s_f_pill_text, theme::colour(guessed ? 0x000000 : theme::kText), 0);

  // How far along, and how long is left.
  const double progress = s_follow.progress(s_now);
  const double to_go = s_follow.to_go_nm(s_now);
  char stats[80] = "";
  if (to_go >= 0 && state != State::Landed && state != State::Arrived) {
    char dist[16], left[24];
    fmt::distance(static_cast<float>(to_go), s_settings->units, dist, sizeof dist);
    const int minutes = s_follow.minutes_left(s_now);
    hours_minutes(minutes < 0 ? 0 : minutes, left, sizeof left);
    snprintf(stats, sizeof stats, "%s to go \xC2\xB7 about %s", dist, left);
  }
  set_text(s_f_stats, stats);
  set_hidden(s_f_bar, progress < 0);
  set_hidden(s_f_from, progress < 0);
  set_hidden(s_f_to, progress < 0);
  if (progress >= 0) {
    lv_obj_set_width(s_f_fill, static_cast<lv_coord_t>(LV_MAX(8, lround(376 * progress))));
    lv_obj_set_style_bg_color(s_f_fill, theme::colour(guessed ? theme::kWarning : theme::kAccent), 0);
    set_text(s_f_from, s_follow.from_code());
    set_text(s_f_to, s_follow.to_code());
  }

  char status[200], age[24];
  hours_minutes(static_cast<int>(s_follow.silent_ms(s_now) / 60000), age, sizeof age);
  switch (state) {
    case State::Live:
      snprintf(status, sizeof status, "Heard %u s ago.", static_cast<unsigned>(s_follow.silent_ms(s_now) / 1000));
      break;
    case State::Landed:
      snprintf(status, sizeof status, "On the ground.");
      break;
    case State::Estimated:
      snprintf(status, sizeof status, "#FF9F0A Not heard for %s.# Out of reach of the receivers; shown where it "
               "should be %s.", age, s_follow.has_to() ? "along its route" : "on its last heading");
      break;
    case State::Arrived:
      snprintf(status, sizeof status, "#FF9F0A Not heard for %s.# It should have reached %s by now.", age,
               s_follow.to_code());
      break;
    default:
      snprintf(status, sizeof status, "#FF9F0A Not heard for %s.# Its route is not known, so where it is now "
               "cannot be guessed.", age);
      break;
  }
  set_text(s_f_status, status);
}

// Altitude against time for the track we hold.
void chart_draw(lv_event_t* e) {
  lv_obj_t* obj = lv_event_get_target(e);
  lv_draw_ctx_t* ctx = lv_event_get_draw_ctx(e);
  const std::vector<TrailPoint>& track = s_store->focus_track();
  const lv_coord_t x0 = obj->coords.x1, y0 = obj->coords.y1;
  const lv_coord_t w = lv_obj_get_width(obj), h = lv_obj_get_height(obj);
  line(ctx, x0, y0 + h - 1, x0 + w, y0 + h - 1, theme::kHairline, 1);
  if (track.size() < 2) {
    draw_label(ctx, x0, y0 + h / 2 - 10, w, "Building the track...", 14, theme::kMuted, LV_TEXT_ALIGN_CENTER);
    return;
  }
  int32_t top = 5000;
  for (const TrailPoint& p : track)
    if (p.alt_ft != kAltUnknown && p.alt_ft > top) top = p.alt_ft;
  top = ((top + 4999) / 5000) * 5000;
  const uint32_t t0 = track.front().ms, t1 = track.back().ms;
  const double span = t1 > t0 ? static_cast<double>(t1 - t0) : 1.0;
  lv_coord_t px = 0, py = 0;
  bool have = false;
  for (const TrailPoint& p : track) {
    if (p.alt_ft == kAltUnknown) continue;
    const lv_coord_t x = static_cast<lv_coord_t>(x0 + lround((p.ms - t0) / span * (w - 6)));
    const lv_coord_t y = static_cast<lv_coord_t>(y0 + h - 3 - lround(static_cast<double>(p.alt_ft) / top * (h - 22)));
    if (have) line(ctx, px, py, x, y, theme::altitude_colour(p.alt_ft, false), 3);
    px = x; py = y; have = true;
  }
  char label[24], value[16];
  fmt::thousands(s_settings->units == Units::Metric ? lround(top * 0.3048) : top, value, sizeof value);
  snprintf(label, sizeof label, "%s %s", value, fmt::altitude_unit(s_settings->units));
  draw_label(ctx, x0, y0, 150, label, 14, theme::kMuted);
}

// ---------------------------------------------------------------- chrome ---

void legend_draw(lv_event_t* e) {
  lv_obj_t* obj = lv_event_get_target(e);
  lv_draw_ctx_t* ctx = lv_event_get_draw_ctx(e);
  static const uint32_t colours[5] = {theme::kAltGround, theme::kAltLow, theme::kAltMid, theme::kAltHigh, theme::kAltCruise};
  const bool metric = s_settings->units == Units::Metric;
  const char* const feet[5] = {"GND", "<5k", "<15k", "<30k", "30k+"};
  const char* const metres[5] = {"GND", "<1.5", "<4.5", "<9", "9 km+"};
  for (int i = 0; i < 5; ++i) {
    const lv_coord_t x = obj->coords.x1 + i * 40, y = obj->coords.y1;
    lv_draw_rect_dsc_t bar;
    lv_draw_rect_dsc_init(&bar);
    bar.bg_color = theme::colour(colours[i]);
    bar.radius = 2;
    lv_area_t area{x, y, static_cast<lv_coord_t>(x + 37), static_cast<lv_coord_t>(y + 4)};
    lv_draw_rect(ctx, &bar, &area);
    draw_label(ctx, x - 4, y + 9, 46, (metric ? metres : feet)[i], 14, theme::kMuted, LV_TEXT_ALIGN_CENTER);
  }
}

void step_range(int direction) {
  if (s_mode == Mode::Follow) {
    // Taking the zoom by hand: back to the aircraft in the middle.
    s_route_view = false;
    int index = 0;
    for (int i = 0; i < kMapStepCount; ++i)
      if (kMapSteps[i] <= s_map_range) index = i;
    index += direction;
    if (index < 0 || index >= kMapStepCount) return;
    s_map_range = kMapSteps[index];
    s_last_panel_ms = 0;
    s_last_radar_ms = 0;
    return;
  }
  if (s_mode == Mode::Tracking && s_auto_range) {
    // Taking the range by hand ends auto-range, starting from what is shown.
    s_auto_range = false;
    s_settings->range_nm = s_track_range ? s_track_range : s_settings->range_nm;
    lv_obj_clear_state(s_t_switch, LV_STATE_CHECKED);
  }
  int index = 0;
  for (int i = 0; i < kRangeStepCount; ++i)
    if (kRangeSteps[i] <= s_settings->range_nm) index = i;
  index += direction;
  if (index < 0 || index >= kRangeStepCount) return;
  s_settings->range_nm = kRangeSteps[index];
  if (s_host && s_host->settings_changed) s_host->settings_changed();
  s_seen_generation = 0xFFFFFFFF;
  s_last_panel_ms = 0;
  s_last_radar_ms = 0;
}

void on_minus(lv_event_t*) { step_range(-1); }
void on_plus(lv_event_t*) { step_range(1); }
void on_back(lv_event_t*) {
  // From the details of a flight being followed, back to it: it never stopped.
  if (s_follow_detail) app_ui_show_follow_page();
  else app_ui_show_list();
}
void on_track(lv_event_t*) { app_ui_track(s_focus); }
void on_follow(lv_event_t*) { app_ui_follow_aircraft(s_focus); }
void on_stop(lv_event_t*) { app_ui_select(s_focus); }
void on_details(lv_event_t*) { app_ui_select(s_focus); }
void on_handle(lv_event_t*) { if (s_host && s_host->open_settings) s_host->open_settings(); }
void on_banner(lv_event_t*) {
  if (s_host && s_host->open_settings && (s_feed.problem || !s_feed.wifi)) s_host->open_settings();
}
void on_auto_range(lv_event_t* e) {
  s_auto_range = lv_obj_has_state(lv_event_get_target(e), LV_STATE_CHECKED);
  s_last_panel_ms = 0;
}
void on_find(lv_event_t*) { app_ui_open_search(); }
void on_follow_stop(lv_event_t*) { app_ui_stop_following(); }
void on_follow_details(lv_event_t*) { app_ui_follow_details(); }
void on_follow_route(lv_event_t*) {
  s_route_view = !s_route_view;
  s_last_panel_ms = 0;
  s_last_radar_ms = 0;
}
void on_follow_again(lv_event_t*) {
  app_ui_stop_following();
  app_ui_open_search();
}

// The keyboard of the "Find a flight" screen: capitals, digits and a hyphen,
// which is all a callsign, a flight number or a registration is made of.
const char* const kSearchKeys[] = {
    "1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "\n",
    "Q", "W", "E", "R", "T", "Y", "U", "I", "O", "P", "\n",
    "A", "S", "D", "F", "G", "H", "J", "K", "L", "-", "\n",
    "Z", "X", "C", "V", "B", "N", "M", "Del", "Find", ""};

void show_typed() {
  char shown[16];
  snprintf(shown, sizeof shown, "%s_", s_typed);
  set_text(s_search_text, shown);
}

void search_key(const char* key) {
  const size_t n = strlen(s_typed);
  if (!strcmp(key, "Del")) {
    if (n > 0) s_typed[n - 1] = '\0';
  } else if (!strcmp(key, "Find")) {
    char clean[12];
    if (search_clean(s_typed, clean, sizeof clean)) app_ui_follow(clean);
    return;
  } else if (n + 1 < sizeof s_typed && strlen(key) == 1) {
    s_typed[n] = key[0];
    s_typed[n + 1] = '\0';
  }
  show_typed();
}

void on_search_key(lv_event_t* e) {
  lv_obj_t* keys = lv_event_get_target(e);
  const uint16_t id = lv_btnmatrix_get_selected_btn(keys);
  if (id == LV_BTNMATRIX_BTN_NONE) return;
  const char* key = lv_btnmatrix_get_btn_text(keys, id);
  if (key != nullptr) search_key(key);
}
void on_search_cancel(lv_event_t*) { set_hidden(s_search, true); }

void on_radar_tap(uint32_t hex) {
  if (s_mode == Mode::Follow) return;
  if (hex) {
    if (s_mode == Mode::Tracking && hex == s_focus) return;
    app_ui_select(hex);
  } else if (s_mode == Mode::Detail) {
    app_ui_show_list();
  }
}

void show_page(Mode mode) {
  s_mode = mode;
  if (mode != Mode::Follow) s_follow_detail = false;
  auto show = [](lv_obj_t* page, bool on) {
    if (on) lv_obj_clear_flag(page, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(page, LV_OBJ_FLAG_HIDDEN);
  };
  show(s_list_page, mode == Mode::List);
  if (s_link) lv_obj_add_flag(s_link, LV_OBJ_FLAG_HIDDEN);
  show(s_detail_page, mode == Mode::Detail || s_follow_detail);
  // Already followed: there is nothing to start from its details.
  show(s_d_track, !s_follow_detail);
  show(s_d_follow, !s_follow_detail);
  show(s_track_page, mode == Mode::Tracking);
  show(s_follow_page, mode == Mode::Follow && !s_follow_detail);
  refresh_place_button();
  s_last_panel_ms = 0;
  s_last_radar_ms = 0;
  s_seen_generation = 0xFFFFFFFF;
}

void refresh_banner() {
  char message[96] = "";
  uint32_t bg = theme::kBannerInfo, fg = theme::kText;
  // While a flight is followed the aircraft near home are not being read, so
  // there is nothing true to say about them.
  // An alert has no banner and no frame: the ring on the scope and the row
  // pinned to the head of the list say it. The banner is for the panel's own
  // troubles.
  if (!s_feed.wifi) {
    snprintf(message, sizeof message, "No WiFi. Tap to choose a network");
    bg = theme::kBannerAmber;
    fg = theme::kWarning;
  } else if (!s_settings->has_home) {
    snprintf(message, sizeof message, "Set your location to start the radar");
    bg = theme::kBannerAmber;
    fg = theme::kWarning;
  } else if (s_feed.problem) {
    snprintf(message, sizeof message, "%s", s_feed.message);
    bg = theme::kBannerAmber;
    fg = theme::kWarning;
  } else if (s_note[0] && s_now < s_note_until) {
    snprintf(message, sizeof message, "%s", s_note);
  }

  // The red edge is for an emergency squawk alone. A military aircraft has its
  // ring on the radar and its coloured row at the head of the list, and the
  // edge only got in the way of the words beneath it.
  if (!message[0]) {
    lv_obj_add_flag(s_banner, LV_OBJ_FLAG_HIDDEN);
  } else {
    set_text(s_banner_label, message);
    lv_obj_set_style_bg_color(s_banner, theme::colour(bg), 0);
    lv_obj_set_style_text_color(s_banner_label, theme::colour(fg), 0);
    lv_obj_clear_flag(s_banner, LV_OBJ_FLAG_HIDDEN);
    // Over the scope, clear of the panel's headings. The feed line gives way
    // to it: a banner always says something more pressing.
    lv_obj_update_layout(s_banner);
    lv_obj_set_pos(s_banner, theme::kScopeCx - lv_obj_get_width(s_banner) / 2, 538);
  }
}

void refresh_chrome() {
  // Feed: a dot and "adsb.fi · 2 s".
  char feed[64];
  uint32_t dot = theme::kMuted;
  if (s_mode == Mode::Follow) {
    using State = FlightFollow::State;
    const State state = s_follow.state(s_now);
    snprintf(feed, sizeof feed, "%s", state == State::Live ? "Following \xC2\xB7 live"
                                      : state == State::Searching ? "Searching"
                                      : state == State::Landed ? "Following \xC2\xB7 landed"
                                      : s_follow.has_aircraft() ? "Following \xC2\xB7 estimated" : "Not following");
    dot = state == State::Live ? theme::kGood : s_follow.has_aircraft() ? theme::kWarning : theme::kMuted;
  } else if (!s_feed.last_ok_ms) {
    snprintf(feed, sizeof feed, "%s", s_feed.wifi ? "Waiting for the feed" : "Offline");
  } else {
    const uint32_t age = (s_now - s_feed.last_ok_ms) / 1000;
    if (age < 60) snprintf(feed, sizeof feed, "%s \xC2\xB7 %u s", s_feed.source, static_cast<unsigned>(age));
    else snprintf(feed, sizeof feed, "%s \xC2\xB7 %u min", s_feed.source, static_cast<unsigned>(age / 60));
    dot = age < 30 ? theme::kGood : age < 90 ? theme::kWarning : theme::kAlarm;
  }
  set_text(s_feed_label, feed);
  lv_obj_set_style_bg_color(s_feed_dot, theme::colour(dot), 0);

  char rain[64] = "";
  if (s_settings->show_rain) {
    if (s_rain.levels == nullptr) {
      snprintf(rain, sizeof rain, "RainViewer \xC2\xB7 waiting");
    } else {
      const uint32_t minutes = (s_rain.age_s + (s_now - s_rain.taken_ms) / 1000) / 60;
      snprintf(rain, sizeof rain, "RainViewer \xC2\xB7 %u min", static_cast<unsigned>(minutes));
    }
  }
  set_text(s_rain_note, rain);

  if (s_mode == Mode::Follow && route_known()) {
    if (s_route_view) route_frame();
  }
  char range_text[16];
  fmt::range(shown_range(), s_settings->units, range_text, sizeof range_text);
  if (route_shown()) snprintf(range_text, sizeof range_text, "Route");
  set_text(s_range_label, range_text);
  lv_obj_set_style_text_font(s_range_label, theme::font(strlen(range_text) > 6 ? 18 : 20), 0);
  set_text(s_range_caption, s_mode == Mode::Tracking && s_auto_range ? "Auto" : "");

  if (s_mode == Mode::Tracking) {
    int others = 0;
    for (const Aircraft& ac : s_store->all())
      if (ac.hex != s_focus && ac.dist_nm <= shown_range()) ++others;
    char note[40];
    snprintf(note, sizeof note, others == 1 ? "%d other hidden" : "%d others hidden", others);
    set_text(s_scope_note, note);
  } else {
    set_text(s_scope_note, "");
  }

  if (s_clock_h >= 0) {
    char clock[16];
    snprintf(clock, sizeof clock, "%02d:%02d", s_clock_h, s_clock_m);
    set_text(s_clock, clock);
  } else {
    set_text(s_clock, "");
  }
  refresh_banner();
  refresh_place_button();
  const bool banner = !lv_obj_has_flag(s_banner, LV_OBJ_FLAG_HIDDEN);
  for (lv_obj_t* obj : {s_feed_dot, s_feed_label}) {
    if (banner) lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_clear_flag(obj, LV_OBJ_FLAG_HIDDEN);
  }
  // The banner lies over the settings handle: one or the other.
  set_hidden(s_handle, banner);
}

// ----------------------------------------------------------------- places ---
// A small button at the top left of the scope drops down the places that are
// set. Picking one moves the radar there and closes the list; a tap anywhere
// else closes it.

lv_obj_t* s_place_btn = nullptr;
lv_obj_t* s_place_catcher = nullptr;  // the list, and the glass that closes it

int places_set() {
  int n = 0;
  for (const Place& p : s_settings->places) n += p.set ? 1 : 0;
  return n;
}

void close_place_menu() {
  if (s_place_catcher) lv_obj_del_async(s_place_catcher);
  s_place_catcher = nullptr;
}

void on_place_pick(lv_event_t* e) {
  const uint8_t index = static_cast<uint8_t>(reinterpret_cast<uintptr_t>(lv_event_get_user_data(e)));
  close_place_menu();
  Settings& st = *s_settings;
  if (index >= kPlaceCount || index == st.place || !st.places[index].set) return;
  places_store(st);
  st.place = index;
  places_apply(st);
  if (s_host && s_host->settings_changed) s_host->settings_changed();
  app_ui_settings_changed();
}

void open_place_menu(lv_event_t*) {
  if (s_place_catcher) {
    close_place_menu();
    return;
  }
  constexpr lv_coord_t kRowH = 52, kMenuW = 220;
  s_place_catcher = plain(lv_layer_top(), 0, 0, 1024, 600);
  lv_obj_add_flag(s_place_catcher, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(s_place_catcher, [](lv_event_t*) { close_place_menu(); }, LV_EVENT_CLICKED, nullptr);
  lv_obj_t* menu = plain(s_place_catcher, 16, 68, kMenuW, kRowH * places_set());
  lv_obj_set_style_bg_color(menu, theme::colour(theme::kCard), 0);
  lv_obj_set_style_bg_opa(menu, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(menu, 14, 0);
  lv_obj_set_style_border_width(menu, 1, 0);
  lv_obj_set_style_border_color(menu, theme::colour(theme::kControl), 0);
  lv_obj_set_style_clip_corner(menu, true, 0);
  lv_obj_add_flag(menu, LV_OBJ_FLAG_CLICKABLE);  // a tap between rows keeps it open
  int row = 0;
  for (uint8_t i = 0; i < kPlaceCount; ++i) {
    if (!s_settings->places[i].set) continue;
    lv_obj_t* item = plain(menu, 0, row * kRowH, kMenuW, kRowH);
    lv_obj_set_style_bg_color(item, theme::colour(theme::kControl), LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(item, LV_OPA_COVER, LV_STATE_PRESSED);
    lv_obj_add_flag(item, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(item, on_place_pick, LV_EVENT_CLICKED, reinterpret_cast<void*>(static_cast<uintptr_t>(i)));
    lv_obj_t* name = text(item, 20, 0, 20, i == s_settings->place ? theme::kAccent : theme::kText,
                          place_label(*s_settings, i));
    lv_obj_align(name, LV_ALIGN_LEFT_MID, 20, 0);
    if (row) hairline(menu, 0, row * kRowH, kMenuW);
    ++row;
  }
}

// A location arrow, pointing up and to the right.
void draw_place_icon(lv_event_t* e) {
  lv_area_t area;
  lv_obj_get_coords(lv_event_get_target(e), &area);
  const float cx = (area.x1 + area.x2) / 2.0f - 1.0f, cy = (area.y1 + area.y2) / 2.0f + 1.0f;
  // Pointing up, then turned 45 degrees clockwise.
  const float shape[4][2] = {{0, -11}, {-8, 9}, {0, 4}, {8, 9}};
  lv_point_t p[4];
  const float c = 0.70710678f;
  for (int k = 0; k < 4; ++k) {
    const float x = shape[k][0], y = shape[k][1];
    p[k].x = static_cast<lv_coord_t>(lroundf(cx + x * c - y * c));
    p[k].y = static_cast<lv_coord_t>(lroundf(cy + x * c + y * c));
  }
  lv_draw_rect_dsc_t dsc;
  lv_draw_rect_dsc_init(&dsc);
  dsc.bg_color = theme::colour(theme::kText);
  // Two halves either side of the notch: each is convex.
  const lv_point_t left[3] = {p[0], p[1], p[2]}, right[3] = {p[0], p[2], p[3]};
  lv_draw_polygon(lv_event_get_draw_ctx(e), &dsc, left, 3);
  lv_draw_polygon(lv_event_get_draw_ctx(e), &dsc, right, 3);
}

// Shown with two places or more to move between, and only on the radar and
// the aircraft details: not while one aircraft is tracked or followed.
void refresh_place_button() {
  if (!s_place_btn) return;
  const bool shown = s_mode != Mode::Follow && s_mode != Mode::Tracking && places_set() >= 2;
  set_hidden(s_place_btn, !shown);
  if (!shown) close_place_menu();
}

void build(lv_obj_t* screen) {
  lv_obj_set_style_bg_color(screen, theme::colour(theme::kBg), 0);
  lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
  lv_obj_clear_flag(screen, LV_OBJ_FLAG_SCROLLABLE);

  radar_view_create(screen, on_radar_tap);

  // Scope chrome. Each piece sits on a black backing so the map does not run
  // through its text.
  // The feed's state sits tight in the bottom left corner, in small type.
  s_feed_dot = plain(screen, 10, 566, 8, 8);
  lv_obj_set_style_radius(s_feed_dot, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_opa(s_feed_dot, LV_OPA_COVER, 0);
  s_feed_label = text(screen, 24, 561, 14, theme::kMuted);
  s_scope_note = text(screen, 24, 543, 14, theme::kMuted);
  // RainViewer asks for its name beside its data.
  // The same size and backing as the feed line above it.
  s_rain_note = text(screen, 24, 579, 14, theme::kMuted);
  for (lv_obj_t* l : {s_feed_label, s_scope_note, s_rain_note}) {
    lv_obj_set_style_bg_color(l, theme::colour(theme::kBg), 0);
    lv_obj_set_style_bg_opa(l, LV_OPA_COVER, 0);
  }

  // The range, at the head of the panel on every page: each page begins below it.
  lv_obj_t* const range_buttons[] = {round_button(screen, kPanelX + 24, 12, '-', on_minus),
                                     round_button(screen, kPanelX + 24 + 44 + 104, 12, '+', on_plus)};
  for (lv_obj_t* b : range_buttons) lv_obj_set_size(b, 44, 44);
  s_range_caption = text(screen, kPanelX + 72, 6, 14, theme::kMuted);
  lv_obj_set_width(s_range_caption, 96);
  lv_obj_set_style_text_align(s_range_caption, LV_TEXT_ALIGN_CENTER, 0);
  s_range_label = text(screen, kPanelX + 72, 22, 20, theme::kText);
  lv_obj_set_width(s_range_label, 96);
  lv_obj_set_style_text_align(s_range_label, LV_TEXT_ALIGN_CENTER, 0);

  s_place_btn = button(screen, 16, 16, 44, 44, "", theme::kControl, open_place_menu);
  lv_obj_set_ext_click_area(s_place_btn, 8);
  lv_obj_add_event_cb(s_place_btn, draw_place_icon, LV_EVENT_DRAW_POST, nullptr);

  lv_obj_t* legend = plain(screen, 388, 30, 200, 30);
  lv_obj_add_event_cb(legend, legend_draw, LV_EVENT_DRAW_MAIN, nullptr);

  hairline(screen, kPanelX, 0, 1, 600);

  // ---- list
  s_list_page = plain(screen, kPanelX + 1, 0, kPanelW - 1, 600);
  lv_obj_t* find = button(s_list_page, kPanelW - 24 - 168, 74, 168, 40, "Find a flight", theme::kControl, on_find, 18);
  lv_obj_set_ext_click_area(find, 8);
  s_list_title = text(s_list_page, 24, 70, 32, theme::kText);
  s_list_sub = text(s_list_page, 24, 106, 14, theme::kMuted);
  hairline(s_list_page, 0, 128, kPanelW);
  s_list_box = plain(s_list_page, 0, 129, kPanelW, 471);
  lv_obj_add_flag(s_list_box, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_scroll_dir(s_list_box, LV_DIR_VER);
  lv_obj_set_scrollbar_mode(s_list_box, LV_SCROLLBAR_MODE_ACTIVE);

  // ---- detail
  s_detail_page = plain(screen, kPanelX + 1, 44, kPanelW - 1, 556);
  round_button(s_detail_page, 20, 24, '<', on_back);
  s_d_call = text(s_detail_page, 90, 22, 32, theme::kText);
  s_d_oper = text(s_detail_page, 90, 60, 18, theme::kMuted);
  lv_obj_set_width(s_d_oper, 200);
  lv_label_set_long_mode(s_d_oper, LV_LABEL_LONG_DOT);
  s_d_reg = text_right(s_detail_page, kPanelW - 24, 28, 24, theme::kText, 130);
  s_d_type = text_right(s_detail_page, kPanelW - 24, 60, 18, theme::kMuted, 100);
  lv_obj_t* photo = s_d_photo_box = plain(s_detail_page, 24, 92, kPhotoBoxW, kPhotoBoxH);
  lv_obj_set_style_bg_color(photo, theme::colour(theme::kCard), 0);
  lv_obj_set_style_bg_opa(photo, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(photo, 16, 0);
  lv_obj_set_style_clip_corner(photo, true, 0);
  s_d_photo_text = text(photo, 0, 0, 18, theme::kMuted);
  lv_obj_center(s_d_photo_text);
  // A tap opens the way back to the photograph's own page.
  lv_obj_add_flag(photo, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(photo, [](lv_event_t*) { app_ui_open_photo_link(); }, LV_EVENT_CLICKED, nullptr);
  s_d_photo_img = lv_img_create(photo);
  lv_obj_center(s_d_photo_img);
  lv_obj_add_flag(s_d_photo_img, LV_OBJ_FLAG_HIDDEN);
  // The photographer's name and the site's, over the foot of the picture.
  s_d_photo_credit = text(photo, 0, 0, 14, theme::kText);
  lv_obj_set_style_bg_color(s_d_photo_credit, lv_color_black(), 0);
  lv_obj_set_style_bg_opa(s_d_photo_credit, LV_OPA_60, 0);
  lv_obj_set_style_pad_hor(s_d_photo_credit, 8, 0);
  lv_obj_set_style_pad_ver(s_d_photo_credit, 3, 0);
  lv_obj_set_style_radius(s_d_photo_credit, 8, 0);
  lv_obj_set_style_max_width(s_d_photo_credit, kPhotoBoxW - 16, 0);
  lv_label_set_long_mode(s_d_photo_credit, LV_LABEL_LONG_DOT);
  lv_obj_align(s_d_photo_credit, LV_ALIGN_BOTTOM_RIGHT, -8, -8);
  lv_obj_add_flag(s_d_photo_credit, LV_OBJ_FLAG_HIDDEN);
  s_d_type_name = text(s_detail_page, 24, 294, 24, theme::kText);
  lv_obj_set_width(s_d_type_name, 376);
  lv_label_set_long_mode(s_d_type_name, LV_LABEL_LONG_DOT);
  s_d_route = text(s_detail_page, 24, 322, 20, theme::kText);
  lv_label_set_recolor(s_d_route, true);
  lv_obj_set_width(s_d_route, 376);
  lv_label_set_long_mode(s_d_route, LV_LABEL_LONG_DOT);
  s_d_going = text(s_detail_page, 24, 347, 14, theme::kText);
  lv_label_set_recolor(s_d_going, true);
  hairline(s_detail_page, 24, 366, 376);
  build_grid(s_detail_page, 376, s_d_val, s_d_unit);
  // Track keeps the radar on home and shows this aircraft alone; Follow moves
  // the map with it, as far as it goes.
  s_d_track = button(s_detail_page, 24, 500, 180, 48, "Track", theme::kAccent, on_track);
  s_d_follow = button(s_detail_page, 24 + 180 + 16, 500, 180, 48, "Follow", theme::kControl, on_follow);

  // ---- tracking
  s_track_page = plain(screen, kPanelX + 1, 52, kPanelW - 1, 548);
  s_t_call = text(s_track_page, 24, 22, 32, theme::kText);
  lv_obj_t* pill = plain(s_track_page, 0, 0, 104, 26);
  lv_obj_set_style_bg_color(pill, theme::colour(theme::kAccent), 0);
  lv_obj_set_style_bg_opa(pill, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(pill, 13, 0);
  lv_obj_align(pill, LV_ALIGN_TOP_RIGHT, -24, 28);
  lv_obj_t* pill_text = text(pill, 0, 0, 14, theme::kText, "TRACKING");
  lv_obj_set_style_text_letter_space(pill_text, 1, 0);
  lv_obj_center(pill_text);
  s_t_sub = text(s_track_page, 24, 60, 18, theme::kMuted);
  hairline(s_track_page, 0, 94, kPanelW);
  s_t_route = text(s_track_page, 24, 108, 20, theme::kText);
  lv_label_set_recolor(s_t_route, true);
  lv_obj_set_width(s_t_route, 376);
  lv_label_set_long_mode(s_t_route, LV_LABEL_LONG_DOT);
  build_grid(s_track_page, 146, s_t_val, s_t_unit);
  hairline(s_track_page, 24, 272, 376);
  lv_obj_t* cap = text(s_track_page, 24, 284, 14, theme::kMuted, "ALTITUDE");
  lv_obj_set_style_text_letter_space(cap, 2, 0);
  s_t_stats = text_right(s_track_page, kPanelW - 24, 284, 14, theme::kMuted, 260);
  s_t_chart = plain(s_track_page, 24, 308, 376, 84);
  lv_obj_add_event_cb(s_t_chart, chart_draw, LV_EVENT_DRAW_MAIN, nullptr);
  text(s_track_page, 24, 414, 24, theme::kText, "Auto range");
  s_t_switch = lv_switch_create(s_track_page);
  lv_obj_set_size(s_t_switch, 64, 34);
  lv_obj_set_pos(s_t_switch, kPanelW - 24 - 64, 410);
  lv_obj_set_style_bg_color(s_t_switch, theme::colour(theme::kControl), LV_PART_MAIN);
  lv_obj_set_style_bg_color(s_t_switch, theme::colour(theme::kAccent),
                            static_cast<lv_style_selector_t>(LV_PART_INDICATOR) | LV_STATE_CHECKED);
  lv_obj_set_style_bg_color(s_t_switch, theme::colour(theme::kText), LV_PART_KNOB);
  lv_obj_set_ext_click_area(s_t_switch, 12);
  lv_obj_add_event_cb(s_t_switch, on_auto_range, LV_EVENT_VALUE_CHANGED, nullptr);
  button(s_track_page, 24, 440 + 24, 240, 56, "Stop tracking", theme::kControl, on_stop);
  button(s_track_page, 24 + 240 + 16, 440 + 24, 120, 56, "Details", theme::kControl, on_details, 20);

  // ---- following a flight
  s_follow_page = plain(screen, kPanelX + 1, 52, kPanelW - 1, 548);
  s_f_call = text(s_follow_page, 24, 22, 32, theme::kText);
  s_f_pill = plain(s_follow_page, 0, 0, 112, 26);
  lv_obj_set_style_bg_opa(s_f_pill, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(s_f_pill, 13, 0);
  lv_obj_align(s_f_pill, LV_ALIGN_TOP_RIGHT, -24, 28);
  s_f_pill_text = text(s_f_pill, 0, 0, 14, theme::kText, "FOLLOWING");
  lv_obj_set_style_text_letter_space(s_f_pill_text, 1, 0);
  lv_obj_center(s_f_pill_text);
  s_f_sub = text(s_follow_page, 24, 60, 18, theme::kMuted);
  hairline(s_follow_page, 0, 94, kPanelW);
  s_f_route = text(s_follow_page, 24, 108, 20, theme::kText);
  lv_label_set_recolor(s_f_route, true);
  lv_obj_set_width(s_f_route, 376);
  lv_label_set_long_mode(s_f_route, LV_LABEL_LONG_DOT);
  s_f_message = text(s_follow_page, 24, 150, 20, theme::kText);
  lv_label_set_recolor(s_f_message, true);
  lv_obj_set_width(s_f_message, 376);
  lv_label_set_long_mode(s_f_message, LV_LABEL_LONG_WRAP);
  s_f_more = text(s_follow_page, 24, 220, 18, theme::kMuted);
  lv_obj_set_width(s_f_more, 376);
  lv_label_set_long_mode(s_f_more, LV_LABEL_LONG_WRAP);
  s_f_live = plain(s_follow_page, 0, 0, kPanelW - 1, 452);
  build_grid(s_f_live, 146, s_f_val, s_f_unit);
  hairline(s_f_live, 24, 272, 376);
  lv_obj_t* fcap = text(s_f_live, 24, 284, 14, theme::kMuted, "ROUTE");
  lv_obj_set_style_text_letter_space(fcap, 2, 0);
  s_f_stats = text_right(s_f_live, kPanelW - 24, 284, 14, theme::kMuted, 300);
  s_f_bar = plain(s_f_live, 24, 312, 376, 8);
  lv_obj_set_style_bg_color(s_f_bar, theme::colour(theme::kControl), 0);
  lv_obj_set_style_bg_opa(s_f_bar, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(s_f_bar, 4, 0);
  s_f_fill = plain(s_f_bar, 0, 0, 8, 8);
  lv_obj_set_style_bg_opa(s_f_fill, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(s_f_fill, 4, 0);
  s_f_from = text(s_f_live, 24, 326, 18, theme::kMuted);
  s_f_to = text_right(s_f_live, kPanelW - 24, 326, 18, theme::kMuted, 80);
  s_f_status = text(s_f_live, 24, 362, 18, theme::kMuted);
  lv_label_set_recolor(s_f_status, true);
  lv_obj_set_width(s_f_status, 376);
  lv_label_set_long_mode(s_f_status, LV_LABEL_LONG_WRAP);
  lv_obj_t* stop = button(s_follow_page, 24, 464, 240, 56, "Stop following", theme::kControl, on_follow_stop);
  s_f_stop_text = lv_obj_get_child(stop, 0);
  s_f_again = button(s_follow_page, 24 + 240 + 16, 464, 120, 56, "Again", theme::kAccent, on_follow_again, 20);
  // In the same place: one is for a flight that was found, the other for one that was not.
  s_f_details = button(s_follow_page, 24 + 240 + 16, 464, 120, 56, "Details", theme::kControl, on_follow_details, 20);
  s_f_stop = stop;
  // Between the two: the whole route, or back to the aircraft in the middle.
  s_f_view = button(s_follow_page, 24 + 164 + 10, 464, 104, 56, "Route", theme::kControl, on_follow_route, 18);

  // The pages are made after the range buttons and lie over them: a page is
  // an object, and an object takes the touches that land on it. Lifted above
  // the pages here, the buttons get their taps; what is made after this, the
  // search and the settings among it, still lies over them.
  for (lv_obj_t* b : range_buttons) lv_obj_move_foreground(b);

  // ---- over everything
  s_clock = text_right(screen, 1024 - 24, 20, 24, theme::kMuted, 90);

  // The settings handle: a 120x5 bar in a hit area a thumb can find.
  lv_obj_t* handle_area = plain(screen, 412, 544, 200, 48);
  lv_obj_add_flag(handle_area, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(handle_area, on_handle, LV_EVENT_CLICKED, nullptr);
  lv_obj_t* handle = s_handle = plain(handle_area, 40, 20, 120, 5);
  lv_obj_set_style_bg_color(handle, theme::colour(0x48484A), 0);
  lv_obj_set_style_bg_opa(handle, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(handle, 3, 0);

  s_banner = lv_obj_create(screen);
  lv_obj_remove_style_all(s_banner);
  lv_obj_set_size(s_banner, LV_SIZE_CONTENT, 40);
  lv_obj_set_style_max_width(s_banner, 560, 0);
  lv_obj_set_style_pad_hor(s_banner, 26, 0);
  lv_obj_set_style_radius(s_banner, 20, 0);
  lv_obj_set_style_bg_opa(s_banner, LV_OPA_COVER, 0);
  lv_obj_clear_flag(s_banner, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(s_banner, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_ext_click_area(s_banner, 10);
  lv_obj_add_event_cb(s_banner, on_banner, LV_EVENT_CLICKED, nullptr);
  s_banner_label = text(s_banner, 0, 0, 18, theme::kText);
  lv_obj_align(s_banner_label, LV_ALIGN_LEFT_MID, 0, 0);
  lv_obj_add_flag(s_banner, LV_OBJ_FLAG_HIDDEN);

  // ---- find a flight: over the whole screen, for the room a keyboard needs
  s_search = plain(screen, 0, 0, 1024, 600);
  lv_obj_set_style_bg_color(s_search, theme::colour(theme::kSheet), 0);
  lv_obj_set_style_bg_opa(s_search, LV_OPA_COVER, 0);
  lv_obj_add_flag(s_search, LV_OBJ_FLAG_CLICKABLE);  // nothing underneath takes the taps
  text(s_search, 40, 28, 32, theme::kText, "Find a flight");
  lv_obj_t* cancel = button(s_search, 1024 - 40 - 130, 24, 130, 48, "Cancel", theme::kControl, on_search_cancel, 20);
  lv_obj_set_ext_click_area(cancel, 8);
  lv_obj_t* field = plain(s_search, 40, 92, 420, 72);
  lv_obj_set_style_bg_color(field, theme::colour(theme::kCard), 0);
  lv_obj_set_style_bg_opa(field, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(field, 14, 0);
  s_search_text = text(field, 20, 14, 32, theme::kText, "_");
  s_search_hint = text(s_search, 488, 96, 18, theme::kMuted,
                       "A callsign (BAW117), a flight number (BA117)\nor a registration (G-VIIX). It is followed\n"
                       "anywhere in the world, wherever it can be heard.");
  lv_obj_t* keys = lv_btnmatrix_create(s_search);
  lv_obj_set_pos(keys, 32, 196);
  lv_obj_set_size(keys, 960, 380);
  lv_btnmatrix_set_map(keys, const_cast<const char**>(kSearchKeys));
  lv_btnmatrix_set_btn_width(keys, 37, 2);
  lv_btnmatrix_set_btn_width(keys, 38, 3);
  lv_obj_set_style_bg_opa(keys, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(keys, 0, 0);
  lv_obj_set_style_pad_all(keys, 0, 0);
  lv_obj_set_style_pad_gap(keys, 10, 0);
  lv_obj_set_style_bg_color(keys, theme::colour(theme::kControl), LV_PART_ITEMS);
  lv_obj_set_style_bg_opa(keys, LV_OPA_COVER, LV_PART_ITEMS);
  lv_obj_set_style_bg_color(keys, theme::colour(theme::kAccent),
                            static_cast<lv_style_selector_t>(LV_PART_ITEMS) | LV_STATE_PRESSED);
  lv_obj_set_style_radius(keys, 12, LV_PART_ITEMS);
  lv_obj_set_style_border_width(keys, 0, LV_PART_ITEMS);
  lv_obj_set_style_shadow_width(keys, 0, LV_PART_ITEMS);
  lv_obj_set_style_text_color(keys, theme::colour(theme::kText), LV_PART_ITEMS);
  lv_obj_set_style_text_font(keys, theme::font(28), LV_PART_ITEMS);
  lv_obj_add_event_cb(keys, on_search_key, LV_EVENT_VALUE_CHANGED, nullptr);
  lv_obj_add_flag(s_search, LV_OBJ_FLAG_HIDDEN);

  show_page(Mode::List);
}

}  // namespace

void app_ui_begin(lv_obj_t* screen, AircraftStore* store, Settings* settings, AlertEngine* alerts,
                  const AppHost* host) {
  s_store = store;
  s_settings = settings;
  s_alerts = alerts;
  s_host = host;
  s_follow.set_home(store->home());
  build(screen);
}

namespace {
void route_to_follow();
}

void app_ui_show_splash(const char* version) {
  if (s_splash != nullptr) return;
  s_splash = plain(lv_layer_top(), 0, 0, 1024, 600);
  lv_obj_set_style_bg_color(s_splash, theme::colour(theme::kBg), 0);
  lv_obj_set_style_bg_opa(s_splash, LV_OPA_COVER, 0);
  lv_obj_add_flag(s_splash, LV_OBJ_FLAG_CLICKABLE);  // nothing beneath is touched by mistake
  lv_obj_t* name = text(s_splash, 0, 0, 52, theme::kText, "SkyRadar");
  lv_obj_align(name, LV_ALIGN_CENTER, 0, -56);
  char line[32];
  snprintf(line, sizeof line, "Version %s", version);
  lv_obj_t* number = text(s_splash, 0, 0, 20, theme::kMuted, line);
  lv_obj_align(number, LV_ALIGN_CENTER, 0, 2);
  lv_obj_t* author = text(s_splash, 0, 0, 20, theme::kText, "By Mark Bateman");
  lv_obj_align(author, LV_ALIGN_CENTER, 0, 48);
  lv_obj_t* licence = text(s_splash, 0, 0, 18, theme::kMuted, "MIT licence");
  lv_obj_align(licence, LV_ALIGN_CENTER, 0, 78);
  s_splash_since = 0;
}

void app_ui_tick(uint32_t now_ms) {
  s_now = now_ms;
  if (s_splash != nullptr) {
    if (s_splash_since == 0) s_splash_since = now_ms ? now_ms : 1;
    if (now_ms - s_splash_since >= kSplashMs) {
      lv_obj_del(s_splash);
      s_splash = nullptr;
    }
  }
  const bool poll = s_store->generation() != s_seen_generation;

  // Rain: ask for the tiles under the picture when the picture moves to other
  // tiles, and every two minutes in case there is a newer reading. The host
  // answers only when what it fetched is new.
  static uint32_t rain_looked_ms = 0;
  if (!s_settings->show_rain) {
    if (s_rain.levels != nullptr) {
      rain_map_free(&s_rain);
      ++s_rain_serial;
      s_last_radar_ms = 0;
    }
    s_rain_asked_any = false;
  } else if (now_ms - rain_looked_ms >= 250 && s_host && s_host->request_rain) {
    rain_looked_ms = now_ms;
    const bool following = s_mode == Mode::Follow && s_follow.has_aircraft();
    if (following || s_settings->has_home) {
      const geo::LatLon centre = following ? s_follow.position_at(now_ms) : s_store->home();
      // From the middle of the picture to its edge: the scope's ring is 288 of its 300 pixels.
      const RainPlan plan = rain_plan(centre.lat, centre.lon, shown_range() * 1.05);
      if (!s_rain_asked_any || plan != s_rain_asked || now_ms - s_rain_asked_ms >= 120000) {
        s_rain_asked_any = true;
        s_rain_asked = plan;
        s_rain_asked_ms = now_ms;
        s_host->request_rain(plan);
      }
    }
  }

  if (poll || now_ms - s_last_panel_ms >= 1000) {
    s_last_panel_ms = now_ms;
    s_seen_generation = s_store->generation();
    // The aircraft in focus has gone: say so, and go back to the list.
    if (s_mode != Mode::List && s_mode != Mode::Follow && !s_store->find(s_focus)) {
      snprintf(s_note, sizeof s_note, "%s", s_mode == Mode::Tracking ? "Tracking ended: the aircraft left coverage"
                                                                   : "That aircraft has left coverage");
      s_note_until = now_ms + 8000;
      app_ui_show_list();
    }
    if (s_mode == Mode::List) rebuild_rows();
    else if (s_mode == Mode::Detail) refresh_detail();
    else if (s_mode == Mode::Follow) {
      route_to_follow();
      if (s_follow_detail && !s_follow.has_aircraft()) {
        s_follow_detail = false;
        show_page(Mode::Follow);
      }
      if (s_follow_detail) refresh_detail();
      else refresh_follow();
    }
    else refresh_tracking();
    refresh_chrome();
  }

  // How often the radar is looked at again between readings: about once per
  // pixel a fast aircraft (500 kt) covers. Zoomed in that is four times a
  // second; zoomed out, where there are most aircraft to draw, once a second.
  const uint32_t pixel_ms = static_cast<uint32_t>(7200.0f * shown_range() / theme::kScopeRadius);
  const uint32_t radar_every_ms = pixel_ms < 250 ? 250 : pixel_ms > 1000 ? 1000 : pixel_ms;
  if (poll || now_ms - s_last_radar_ms >= radar_every_ms) {
    s_last_radar_ms = now_ms;
    RadarState state;
    state.store = s_store;
    state.settings = s_settings;
    state.alerts = s_alerts;
    state.range_nm = shown_range();
    state.selected_hex = s_mode == Mode::Detail ? s_focus : 0;
    state.only_hex = s_mode == Mode::Tracking ? s_focus : 0;
    state.show_alert_ring = s_alerts->active_kind() == AlertKind::Military && s_mode != Mode::Tracking;
    state.now_ms = now_ms;
    state.follow = s_mode == Mode::Follow ? &s_follow : nullptr;
    state.fixed_centre = route_shown();
    state.centre = s_route_centre;
    state.rain = s_settings->show_rain && s_rain.levels != nullptr ? &s_rain : nullptr;
    state.rain_serial = s_rain_serial;
    radar_view_update(state);
  }
}

void app_ui_on_poll(const AlertEvent& event, uint32_t now_ms) {
  s_now = now_ms;
  if (event.kind == AlertKind::None) return;
  if (event.sound && s_host) {
    if (s_host->play_cue) s_host->play_cue(event.kind == AlertKind::Emergency ? kCueEmergency : kCueMilitary);
    // An alert that may sound may also be seen: the screen lights, and goes
    // dark again as it does after a touch.
    if (s_host->wake_screen) s_host->wake_screen();
  }
  s_last_panel_ms = 0;
}

void app_ui_set_lookup(uint32_t hex, const LookupInfo& info) {
  for (CachedLookup& c : s_lookups)
    if (c.hex == hex) { c.info = info; s_last_panel_ms = 0; return; }
  if (s_lookups.size() >= 64) s_lookups.erase(s_lookups.begin());
  s_lookups.push_back({hex, info});
  s_last_panel_ms = 0;
}

namespace {
// Hands the followed flight its route, once the lookup has it.
void route_to_follow() {
  const LookupInfo* info = lookup_for(s_follow.hex());
  if (info == nullptr || info->state != LookupInfo::kReady) return;
  s_follow.set_route(info->has_from, {info->from_lat, info->from_lon}, info->from_code, info->has_to,
                     {info->to_lat, info->to_lon}, info->to_code);
}
}  // namespace

void app_ui_open_search() {
  s_typed[0] = '\0';
  show_typed();
  set_hidden(s_search, false);
}

void app_ui_follow(const char* query) {
  char clean[12];
  if (!search_clean(query, clean, sizeof clean)) return;
  set_hidden(s_search, true);
  s_focus = 0;
  s_store->set_focus(0);
  s_follow.set_home(s_store->home());
  s_follow.start(clean);
  s_follow_detail = false;
  s_route_view = s_settings->follow_route;
  s_map_range = 500;
  show_page(Mode::Follow);
  if (s_host && s_host->follow_start) s_host->follow_start(clean, 0);
}

void app_ui_follow_aircraft(uint32_t hex) {
  const Aircraft* ac = s_store->find(hex);
  if (!ac) return;
  const Aircraft known = *ac;
  // The track held for it, if it is the one in focus; its short tail if not.
  std::vector<TrailPoint> track;
  if (s_store->focus() == hex) track = s_store->focus_track();
  else track.assign(known.trail, known.trail + known.trail_len);
  s_follow.set_home(s_store->home());
  s_follow.adopt(known, track, s_now);
  s_focus = 0;
  s_store->set_focus(0);
  // Close in to begin with: it is somewhere on the radar.
  s_follow_detail = false;
  s_route_view = s_settings->follow_route;
  s_map_range = 100;
  show_page(Mode::Follow);
  route_to_follow();
  if (s_host && s_host->follow_start) s_host->follow_start(s_follow.query(), hex);
}

void app_ui_follow_report(const FollowReport& report) {
  if (s_mode != Mode::Follow) return;
  const bool first = !s_follow.has_aircraft();
  s_follow.report(report, s_now);
  if (first && s_follow.has_aircraft()) {
    // Now there is an aircraft to ask about: who flies it, and where to.
    const LookupInfo* have = lookup_for(s_follow.hex());
    if ((!have || have->state == LookupInfo::kNone) && s_host && s_host->request_lookup) {
      LookupInfo loading;
      loading.state = LookupInfo::kLoading;
      app_ui_set_lookup(s_follow.hex(), loading);
      s_host->request_lookup(s_follow.hex(), s_follow.aircraft().flight);
    }
  }
  route_to_follow();
  s_last_panel_ms = 0;
  s_last_radar_ms = 0;
}

void app_ui_stop_following() {
  if (s_mode != Mode::Follow) return;
  s_follow.stop();
  if (s_host && s_host->follow_stop) s_host->follow_stop();
  app_ui_show_list();
}

bool app_ui_following() { return s_mode == Mode::Follow; }

void app_ui_describe(char* out, size_t size) {
  if (size == 0) return;
  out[0] = '\0';
  if (s_settings == nullptr || s_store == nullptr) return;
  const Settings& st = *s_settings;
  size_t at = 0;
  auto add = [&](const char* fmt, auto... args) {
    if (at >= size) return;
    const int n = snprintf(out + at, size - at, fmt, args...);
    if (n > 0) at += static_cast<size_t>(n);
    if (at >= size) at = size - 1;
  };
  char who[12] = "";
  if (s_focus != 0) {
    const Aircraft* ac = s_store->find(s_focus);
    if (ac != nullptr && ac->flight[0] != '\0') snprintf(who, sizeof who, "%s", ac->flight);
    else snprintf(who, sizeof who, "%06lX", static_cast<unsigned long>(s_focus));
  }
  switch (s_mode) {
    case Mode::List: add("Radar and list"); break;
    case Mode::Detail: add("Detail of %s", who); break;
    case Mode::Tracking: add("Track of %s%s", who, s_auto_range ? ", auto-range" : ""); break;
    case Mode::Follow:
      if (s_follow.has_aircraft()) add("Follow of %s%s", who[0] ? who : "a flight", s_route_view ? ", route view" : "");
      else add("Follow, searching");
      if (s_follow_detail) add(", details open");
      break;
  }
  add(", %u nm, %u held", static_cast<unsigned>(shown_range()), static_cast<unsigned>(s_store->all().size()));
  if (s_search != nullptr && !lv_obj_has_flag(s_search, LV_OBJ_FLAG_HIDDEN)) add(", search open");
  if (s_place_catcher != nullptr) add(", places open");

  add(".\nFilters:");
  const size_t before = at;
  if (st.mil_only) add(" military only,");
  if (st.mil_first) add(" military first,");
  if (st.alt_min_ft > 0 || st.alt_max_ft > 0) {
    add(" %ld-", static_cast<long>(st.alt_min_ft));
    if (st.alt_max_ft > 0) add("%ld ft,", static_cast<long>(st.alt_max_ft));
    else add("any ft,");
  }
  if (st.show_ground) add(" ground shown,");
  if (st.max_ac > 0) add(" nearest %u,", static_cast<unsigned>(st.max_ac));
  if (at == before) add(" none,");
  if (at > 0 && out[at - 1] == ',') out[--at] = '\0';

  static const char* const TRAILS[] = {"off", "short", "medium", "long"};
  static const char* const FEED[] = {"adsb.fi", "adsb.lol", "Automatic", "Local"};
  const unsigned trails = static_cast<unsigned>(st.trails);
  const unsigned feed = static_cast<unsigned>(st.feed);
  add(".\nMap %s%s%s%s%s, trails %s, feed %s every %u s.", st.map_fill ? "colour" : "plain",
      st.show_rain ? ", rain" : "", st.show_bases ? ", bases" : "", st.show_airports ? "" : ", no airports",
      st.show_labels ? "" : ", no labels", trails < 4 ? TRAILS[trails] : "?", feed < 4 ? FEED[feed] : "?",
      static_cast<unsigned>(st.poll_s));
}
void app_ui_search_key(const char* key) { search_key(key); }
void app_ui_step_range(int direction) { step_range(direction); }
void app_ui_follow_route_view(bool on) { s_route_view = on; s_last_panel_ms = 0; s_last_radar_ms = 0; }

void app_ui_set_feed(const FeedStatus& status) { s_feed = status; }

void app_ui_set_clock(int hour, int minute) {
  s_clock_h = hour;
  s_clock_m = minute;
}

void app_ui_settings_changed() {
  s_seen_generation = 0xFFFFFFFF;
  s_last_panel_ms = 0;
  s_last_radar_ms = 0;
}

void app_ui_show_list() {
  s_focus = 0;
  s_store->set_focus(0);
  show_page(Mode::List);
}

void drop_photo() {
  if (s_link) lv_obj_add_flag(s_link, LV_OBJ_FLAG_HIDDEN);
  if (s_d_photo_img) {
    lv_obj_add_flag(s_d_photo_img, LV_OBJ_FLAG_HIDDEN);
    lv_img_cache_invalidate_src(&s_photo.dsc);
  }
  photo_free(&s_photo.image);
  s_photo.hex = 0;
  s_photo.state = PhotoState::None;
}

// The details of the flight being followed, which goes on being followed:
// the back button returns to it.
void app_ui_follow_details() {
  if (s_mode != Mode::Follow || !s_follow.has_aircraft()) return;
  const uint32_t hex = s_follow.hex();
  if (s_photo.hex != hex) {
    drop_photo();
    if (s_settings->photos_on && s_host && s_host->request_photo) {
      s_photo.hex = hex;
      s_photo.state = PhotoState::Loading;
      s_host->request_photo(hex);
    }
  }
  s_follow_detail = true;
  show_page(Mode::Follow);
}

void app_ui_show_follow_page() {
  if (s_mode != Mode::Follow) return;
  s_follow_detail = false;
  show_page(Mode::Follow);
}

void app_ui_set_rain(RainMap* map) {
  rain_map_free(&s_rain);
  s_rain = *map;
  s_rain.taken_ms = s_now;
  map->levels = nullptr;
  ++s_rain_serial;
  s_last_radar_ms = 0;
  s_last_panel_ms = 0;
}

// planespotters.net lets a thumbnail be shown when it carries the
// photographer's credit and links back to the photograph's own page. A panel
// has nothing to click through with, so the link is a QR code for a phone.
void app_ui_open_photo_link() {
  if (s_photo.state != PhotoState::Ready || s_photo.image.link[0] == '\0') return;
  if (s_link == nullptr) {
    s_link = plain(lv_scr_act(), 0, 0, 1024, 600);
    lv_obj_set_style_bg_color(s_link, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(s_link, LV_OPA_80, 0);
    lv_obj_add_flag(s_link, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(s_link, [](lv_event_t*) { lv_obj_add_flag(s_link, LV_OBJ_FLAG_HIDDEN); },
                        LV_EVENT_CLICKED, nullptr);
    lv_obj_t* card = plain(s_link, 0, 0, 440, 500);
    lv_obj_center(card);
    lv_obj_clear_flag(card, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(card, LV_OBJ_FLAG_EVENT_BUBBLE);
    lv_obj_set_style_bg_color(card, theme::colour(theme::kCard), 0);
    lv_obj_set_style_bg_opa(card, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(card, 24, 0);
    lv_obj_t* title = text(card, 0, 0, 24, theme::kText, "See this photograph");
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 24);
    // Dark on white with a white edge: what a phone's camera reads best.
    lv_obj_t* paper = plain(card, 0, 0, 300, 300);
    lv_obj_align(paper, LV_ALIGN_TOP_MID, 0, 70);
    lv_obj_set_style_bg_color(paper, lv_color_white(), 0);
    lv_obj_set_style_bg_opa(paper, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(paper, 12, 0);
    s_link_qr = lv_qrcode_create(paper, 268, lv_color_black(), lv_color_white());
    lv_obj_center(s_link_qr);
    s_link_credit = text(card, 0, 0, 18, theme::kText);
    lv_obj_set_width(s_link_credit, 400);
    lv_obj_set_style_text_align(s_link_credit, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_long_mode(s_link_credit, LV_LABEL_LONG_DOT);
    lv_obj_align(s_link_credit, LV_ALIGN_TOP_MID, 0, 388);
    lv_obj_t* hint = text(card, 0, 0, 14, theme::kMuted, "Scan to open it on planespotters.net. Tap to close.");
    lv_obj_align(hint, LV_ALIGN_TOP_MID, 0, 446);
  }
  lv_qrcode_update(s_link_qr, s_photo.image.link, static_cast<uint32_t>(strlen(s_photo.image.link)));
  set_text(s_link_credit, s_photo.image.credit);
  lv_obj_clear_flag(s_link, LV_OBJ_FLAG_HIDDEN);
  lv_obj_move_foreground(s_link);
}

void app_ui_set_photo(uint32_t hex, const PhotoImage& image) {
  PhotoImage taken = image;
  // An answer for an aircraft that is no longer the one open is not wanted.
  if (hex != s_photo.hex || s_photo.state != PhotoState::Loading) {
    photo_free(&taken);
    return;
  }
  if (taken.pixels == nullptr) {
    s_photo.state = PhotoState::Missing;
  } else {
    s_photo.image = taken;
    s_photo.state = PhotoState::Ready;
    s_photo.dsc = {};
    s_photo.dsc.header.cf = LV_IMG_CF_TRUE_COLOR;
    s_photo.dsc.header.w = static_cast<uint32_t>(taken.width);
    s_photo.dsc.header.h = static_cast<uint32_t>(taken.height);
    s_photo.dsc.data_size = static_cast<uint32_t>(taken.width) * taken.height * 2;
    s_photo.dsc.data = reinterpret_cast<const uint8_t*>(taken.pixels);
    lv_img_cache_invalidate_src(&s_photo.dsc);
    lv_img_set_src(s_d_photo_img, &s_photo.dsc);
    set_text(s_d_photo_credit, taken.credit);
  }
  s_last_panel_ms = 0;
}

void app_ui_select(uint32_t hex) {
  const Aircraft* ac = s_store->find(hex);
  if (!ac) return;
  if (s_photo.hex != hex) {
    drop_photo();
    if (s_settings->photos_on && s_host && s_host->request_photo) {
      s_photo.hex = hex;
      s_photo.state = PhotoState::Loading;
      s_host->request_photo(hex);
    }
  }
  s_focus = hex;
  s_store->set_focus(hex);
  const LookupInfo* have = lookup_for(hex);
  if ((!have || have->state == LookupInfo::kNone) && s_host && s_host->request_lookup) {
    LookupInfo loading;
    loading.state = LookupInfo::kLoading;
    app_ui_set_lookup(hex, loading);
    s_host->request_lookup(hex, ac->flight);
  }
  show_page(Mode::Detail);
}

void app_ui_track(uint32_t hex) {
  if (!s_store->find(hex)) return;
  s_focus = hex;
  s_store->set_focus(hex);
  s_track_start_ms = s_now;
  // Track thins the scope to one aircraft and leaves the range alone; the
  // switch on its page is there for one about to fly off the edge.
  s_auto_range = false;
  s_track_range = 0;
  lv_obj_clear_state(s_t_switch, LV_STATE_CHECKED);
  show_page(Mode::Tracking);
}
