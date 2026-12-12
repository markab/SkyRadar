#include "radar_view.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/basemap.h"
#include "core/format.h"
#include "theme.h"

namespace {

using theme::kScopeCx;
using theme::kScopeCy;
using theme::kScopeRadius;
using theme::kScopeSize;

lv_obj_t* s_canvas = nullptr;
lv_obj_t* s_overlay = nullptr;
lv_color_t* s_canvas_buf = nullptr;
RadarTapHandler s_on_tap = nullptr;
RadarState s_state;

// What the background was last drawn for.
struct BackgroundKey {
  uint16_t range_nm;
  double lat, lon;
  uint8_t layers;
  uint8_t units;
  bool operator==(const BackgroundKey& o) const {
    return range_nm == o.range_nm && lat == o.lat && lon == o.lon && layers == o.layers &&
           units == o.units;
  }
};
BackgroundKey s_drawn{0, 0, 0, 0xFF, 0};

// Where each drawn aircraft ended up, for taps.
struct Hit {
  uint32_t hex;
  lv_coord_t x, y;
};
Hit s_hits[AircraftStore::kCapacity];
int s_hit_count = 0;

geo::Projection projection(uint16_t range_nm) {
  geo::Projection p;
  p.home = s_state.store ? s_state.store->home() : geo::LatLon{0, 0};
  p.px_per_nm = static_cast<double>(kScopeRadius) / range_nm;
  p.cx = kScopeCx;
  p.cy = kScopeCy;
  return p;
}

// ------------------------------------------------------------ background ---

void canvas_line(lv_coord_t x1, lv_coord_t y1, lv_coord_t x2, lv_coord_t y2, uint32_t rgb,
                 lv_coord_t width, lv_opa_t opa = LV_OPA_COVER) {
  lv_draw_line_dsc_t dsc;
  lv_draw_line_dsc_init(&dsc);
  dsc.color = theme::colour(rgb);
  dsc.width = width;
  dsc.opa = opa;
  lv_point_t pts[2] = {{x1, y1}, {x2, y2}};
  lv_canvas_draw_line(s_canvas, pts, 2, &dsc);
}

void canvas_text(lv_coord_t x, lv_coord_t y, const char* text, uint32_t rgb, int px,
                 lv_text_align_t align = LV_TEXT_ALIGN_LEFT, lv_coord_t width = 120) {
  lv_draw_label_dsc_t dsc;
  lv_draw_label_dsc_init(&dsc);
  dsc.color = theme::colour(rgb);
  dsc.font = theme::font(px);
  dsc.align = align;
  lv_canvas_draw_text(s_canvas, x, y, width, &dsc, text);
}

// Cohen-Sutherland would be tidier; a bounding test is enough because LVGL
// clips to the canvas anyway. This only keeps wild coordinates out of it.
bool near_canvas(double x, double y) {
  return x > -2000 && x < kScopeSize + 2000 && y > -2000 && y < kScopeSize + 2000;
}

void draw_layer(const BasemapLayer& layer, const geo::Projection& proj, double reach_nm,
                uint32_t rgb) {
  const geo::LatLon home = proj.home;
  // A box in map units that certainly holds everything within reach.
  const double dlat = reach_nm / 60.0;
  double coslat = cos(home.lat * geo::kDegToRad);
  if (coslat < 0.05) coslat = 0.05;
  const double dlon = dlat / coslat;
  const int lo_lat = static_cast<int>(floor((home.lat - dlat) * kBasemapScale));
  const int hi_lat = static_cast<int>(ceil((home.lat + dlat) * kBasemapScale));
  const int lo_lon = static_cast<int>(floor((home.lon - dlon) * kBasemapScale));
  const int hi_lon = static_cast<int>(ceil((home.lon + dlon) * kBasemapScale));

  for (uint32_t r = 0; r < layer.run_count; ++r) {
    const BasemapRun& run = layer.runs[r];
    if (run.max_lat < lo_lat || run.min_lat > hi_lat) continue;
    if (run.max_lon < lo_lon || run.min_lon > hi_lon) continue;
    double px = 0, py = 0;
    bool have = false;
    for (uint16_t i = 0; i < run.count; ++i) {
      const BasemapPoint& pt = layer.points[run.first + i];
      double x, y;
      proj.to_xy({pt.lat / static_cast<double>(kBasemapScale),
                  pt.lon / static_cast<double>(kBasemapScale)}, &x, &y);
      if (have && near_canvas(x, y) && near_canvas(px, py)) {
        const bool off = (x < 0 && px < 0) || (y < 0 && py < 0) ||
                         (x > kScopeSize && px > kScopeSize) || (y > kScopeSize && py > kScopeSize);
        if (!off)
          canvas_line(static_cast<lv_coord_t>(lround(px)), static_cast<lv_coord_t>(lround(py)),
                      static_cast<lv_coord_t>(lround(x)), static_cast<lv_coord_t>(lround(y)), rgb, 1);
      }
      px = x; py = y; have = true;
    }
  }
}

void draw_airports(const geo::Projection& proj, uint16_t range_nm) {
  // Small fields only when zoomed in: at 250 nm they would be confetti.
  const bool medium = range_nm <= 50;
  const double reach = range_nm * 1.05;
  const geo::LatLon home = proj.home;
  const double dlat = reach / 60.0;
  for (uint16_t i = 0; i < basemap_airport_count; ++i) {
    const BasemapAirport& ap = basemap_airports[i];
    if (!ap.large && !medium) continue;
    const double lat = ap.lat / static_cast<double>(kBasemapScale);
    if (fabs(lat - home.lat) > dlat) continue;
    const geo::LatLon at{lat, ap.lon / static_cast<double>(kBasemapScale)};
    if (geo::distance_nm(home, at) > reach) continue;
    double x, y;
    proj.to_xy(at, &x, &y);
    const lv_coord_t cx = static_cast<lv_coord_t>(lround(x)), cy = static_cast<lv_coord_t>(lround(y));
    // A small diamond.
    canvas_line(cx - 5, cy, cx, cy - 5, theme::kAirport, 1);
    canvas_line(cx, cy - 5, cx + 5, cy, theme::kAirport, 1);
    canvas_line(cx + 5, cy, cx, cy + 5, theme::kAirport, 1);
    canvas_line(cx, cy + 5, cx - 5, cy, theme::kAirport, 1);
    canvas_text(cx + 9, cy - 8, ap.iata, theme::kAirport, 14);
  }
}

void draw_background() {
  const Settings& st = *s_state.settings;
  const uint16_t range = s_state.range_nm;
  const geo::Projection proj = projection(range);

  lv_canvas_fill_bg(s_canvas, theme::colour(theme::kBg), LV_OPA_COVER);

  // The map first, so the rings read over it. It runs on into the corners.
  const double reach = range * 1.9;
  if (st.show_borders) draw_layer(basemap_borders, proj, reach, theme::kBorder);
  if (st.show_coast) draw_layer(basemap_coast, proj, reach, theme::kCoast);
  if (st.show_airports) draw_airports(proj, range);

  // Rings, with the cross through home.
  const uint16_t step = radar_ring_step(range);
  lv_draw_arc_dsc_t arc;
  lv_draw_arc_dsc_init(&arc);
  arc.color = theme::colour(theme::kRing);
  arc.width = 1;
  if (st.show_rings) {
    for (uint16_t nm = step; nm < range; nm += step) {
      const lv_coord_t r = static_cast<lv_coord_t>(lround(nm * proj.px_per_nm));
      lv_canvas_draw_arc(s_canvas, kScopeCx, kScopeCy, r, 0, 360, &arc);
    }
    canvas_line(kScopeCx - kScopeRadius, kScopeCy, kScopeCx + kScopeRadius, kScopeCy, theme::kRing, 1);
    canvas_line(kScopeCx, kScopeCy - kScopeRadius, kScopeCx, kScopeCy + kScopeRadius, theme::kRing, 1);
  }
  // The outer ring is always there: it is the edge of what is shown.
  arc.color = theme::colour(0x48484A);
  lv_canvas_draw_arc(s_canvas, kScopeCx, kScopeCy, kScopeRadius, 0, 360, &arc);

  if (st.show_rings) {
    // Ring distances down the south-east diagonal, the unit on the outer one.
    for (uint16_t nm = step; nm <= range; nm += step) {
      const double r = nm * proj.px_per_nm;
      char text[16];
      if (nm + step > range) fmt::range(nm, st.units, text, sizeof text);
      else {
        char unit_text[16];
        fmt::range(nm, st.units, unit_text, sizeof unit_text);
        snprintf(text, sizeof text, "%ld", strtol(unit_text, nullptr, 10));
      }
      const lv_coord_t x = static_cast<lv_coord_t>(lround(kScopeCx + r * 0.7071)) + 4;
      const lv_coord_t y = static_cast<lv_coord_t>(lround(kScopeCy + r * 0.7071)) + 2;
      lv_draw_rect_dsc_t back;
      lv_draw_rect_dsc_init(&back);
      back.bg_color = theme::colour(theme::kBg);
      lv_point_t size;
      lv_txt_get_size(&size, text, theme::font(14), 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
      lv_canvas_draw_rect(s_canvas, x - 3, y, size.x + 6, size.y, &back);
      canvas_text(x, y, text, theme::kMuted, 14);
    }
  }

  // Compass letters just inside the ring; home at the centre.
  struct { const char* t; lv_coord_t dx, dy; } letters[] = {
      {"N", 0, -kScopeRadius + 6}, {"S", 0, kScopeRadius - 24},
      {"E", kScopeRadius - 16, -9}, {"W", -kScopeRadius + 16, -9}};
  for (auto& l : letters) {
    lv_draw_rect_dsc_t back;
    lv_draw_rect_dsc_init(&back);
    back.bg_color = theme::colour(theme::kBg);
    lv_canvas_draw_rect(s_canvas, kScopeCx + l.dx - 9, kScopeCy + l.dy, 18, 18, &back);
    canvas_text(kScopeCx + l.dx - 30, kScopeCy + l.dy, l.t, theme::kText, 14, LV_TEXT_ALIGN_CENTER, 60);
  }
  lv_draw_arc_dsc_t home;
  lv_draw_arc_dsc_init(&home);
  home.color = theme::colour(theme::kText);
  home.width = 2;
  lv_canvas_draw_arc(s_canvas, kScopeCx, kScopeCy, 7, 0, 360, &home);
  home.width = 3;
  lv_canvas_draw_arc(s_canvas, kScopeCx, kScopeCy, 3, 0, 360, &home);

  lv_obj_invalidate(s_canvas);
}

// -------------------------------------------------------------- aircraft ---

uint32_t aircraft_colour(const Aircraft& ac) {
  if (ac.emergency()) return theme::kEmergency;
  if (ac.military) return theme::kMilitary;
  return theme::altitude_colour(ac.alt_ft == kAltUnknown ? 0 : ac.alt_ft, ac.on_ground);
}

void rotate(float deg, float x, float y, float* ox, float* oy) {
  const float r = deg * static_cast<float>(geo::kDegToRad);
  const float c = cosf(r), s = sinf(r);
  *ox = x * c - y * s;
  *oy = x * s + y * c;
}

void draw_line(lv_draw_ctx_t* ctx, lv_coord_t x1, lv_coord_t y1, lv_coord_t x2, lv_coord_t y2,
               uint32_t rgb, lv_coord_t width, lv_opa_t opa = LV_OPA_COVER, bool dashed = false) {
  lv_draw_line_dsc_t dsc;
  lv_draw_line_dsc_init(&dsc);
  dsc.color = theme::colour(rgb);
  dsc.width = width;
  dsc.opa = opa;
  dsc.round_start = dsc.round_end = width > 2;
  if (dashed) { dsc.dash_width = 6; dsc.dash_gap = 5; }
  lv_point_t a{x1, y1}, b{x2, y2};
  lv_draw_line(ctx, &dsc, &a, &b);
}

void draw_circle(lv_draw_ctx_t* ctx, lv_coord_t x, lv_coord_t y, lv_coord_t radius, uint32_t rgb,
                 lv_coord_t width, lv_opa_t opa = LV_OPA_COVER) {
  lv_draw_arc_dsc_t dsc;
  lv_draw_arc_dsc_init(&dsc);
  dsc.color = theme::colour(rgb);
  dsc.width = width;
  dsc.opa = opa;
  lv_point_t c{x, y};
  lv_draw_arc(ctx, &dsc, &c, radius, 0, 360);
}

void draw_text(lv_draw_ctx_t* ctx, lv_coord_t x, lv_coord_t y, const char* text, uint32_t rgb, int px) {
  lv_draw_label_dsc_t dsc;
  lv_draw_label_dsc_init(&dsc);
  dsc.color = theme::colour(rgb);
  dsc.font = theme::font(px);
  lv_area_t area{x, y, static_cast<lv_coord_t>(x + 300), static_cast<lv_coord_t>(y + 40)};
  lv_draw_label(ctx, &dsc, &area, text, nullptr);
}

void fill_triangle(lv_draw_ctx_t* ctx, lv_coord_t cx, lv_coord_t cy, float track, float scale,
                   const float pts[3][2], uint32_t rgb) {
  lv_draw_rect_dsc_t dsc;
  lv_draw_rect_dsc_init(&dsc);
  dsc.bg_color = theme::colour(rgb);
  lv_point_t out[3];
  for (int i = 0; i < 3; ++i) {
    float x, y;
    rotate(track, pts[i][0] * scale, pts[i][1] * scale, &x, &y);
    out[i].x = static_cast<lv_coord_t>(cx + lroundf(x));
    out[i].y = static_cast<lv_coord_t>(cy + lroundf(y));
  }
  lv_draw_triangle(ctx, &dsc, out);
}

}  // namespace

uint16_t radar_ring_step(uint16_t range_nm) {
  if (range_nm <= 5) return 1;
  if (range_nm <= 10) return 2;
  if (range_nm <= 25) return 5;
  if (range_nm <= 50) return 10;
  if (range_nm <= 100) return 25;
  return 50;
}

void radar_draw_glyph(lv_draw_ctx_t* ctx, lv_coord_t x, lv_coord_t y, const Aircraft& ac, float scale) {
  const uint32_t rgb = aircraft_colour(ac);
  const float track = ac.track < 0 ? 0 : ac.track;
  if (ac.emergency()) draw_circle(ctx, x, y, static_cast<lv_coord_t>(17 * scale), theme::kEmergency, 2);
  if (ac.military) {
    // A broad delta: a different shape, not only a different colour.
    static const float delta[3][2] = {{0, -12}, {11, 9}, {-11, 9}};
    fill_triangle(ctx, x, y, track, scale, delta, rgb);
  } else if (ac.track < 0 || (ac.gs >= 0 && ac.gs < 30 && !ac.on_ground)) {
    // No direction worth showing (hovering, or the feed gave none): a dot.
    draw_circle(ctx, x, y, static_cast<lv_coord_t>(5 * scale), rgb, static_cast<lv_coord_t>(5 * scale));
  } else {
    // A dart: two triangles either side of a notch at the tail.
    const float s = ac.on_ground ? 0.75f * scale : scale;
    static const float left[3][2] = {{0, -11}, {0, 5}, {-8, 9}};
    static const float right[3][2] = {{0, -11}, {8, 9}, {0, 5}};
    fill_triangle(ctx, x, y, track, s, left, rgb);
    fill_triangle(ctx, x, y, track, s, right, rgb);
  }
  if (ac.emergency()) draw_circle(ctx, x, y, 2, 0xFFFFFF, 3);
}

namespace {

struct Box {
  lv_coord_t x1, y1, x2, y2;
};
bool overlaps(const Box& a, const Box& b) {
  return a.x1 < b.x2 && b.x1 < a.x2 && a.y1 < b.y2 && b.y1 < a.y2;
}

void overlay_draw(lv_event_t* e) {
  lv_obj_t* obj = lv_event_get_target(e);
  lv_draw_ctx_t* ctx = lv_event_get_draw_ctx(e);
  if (!s_state.store || !s_state.settings) return;
  const Settings& st = *s_state.settings;
  const lv_coord_t ox = obj->coords.x1, oy = obj->coords.y1;
  const geo::Projection proj = projection(s_state.range_nm);
  const uint32_t now = s_state.now_ms;

  // Keep everything inside the outer ring: beyond it the feed was not asked.
  const lv_area_t* old_clip = ctx->clip_area;
  lv_area_t clip;
  lv_area_t scope{ox, oy, static_cast<lv_coord_t>(ox + kScopeSize - 1), static_cast<lv_coord_t>(oy + kScopeSize - 1)};
  if (!_lv_area_intersect(&clip, old_clip, &scope)) return;
  ctx->clip_area = &clip;

  // The military alert distance, while an alert is up.
  if (s_state.show_alert_ring && st.al_mil_nm > 0 && st.al_mil_nm <= s_state.range_nm) {
    const double r = st.al_mil_nm * proj.px_per_nm;
    const int segments = 72;
    for (int i = 0; i < segments; i += 2) {
      const double a1 = i * 2 * geo::kPi / segments, a2 = (i + 1) * 2 * geo::kPi / segments;
      draw_line(ctx, static_cast<lv_coord_t>(ox + kScopeCx + lround(r * sin(a1))),
                static_cast<lv_coord_t>(oy + kScopeCy - lround(r * cos(a1))),
                static_cast<lv_coord_t>(ox + kScopeCx + lround(r * sin(a2))),
                static_cast<lv_coord_t>(oy + kScopeCy - lround(r * cos(a2))), theme::kAlarm, 2);
    }
  }

  static Box placed[AircraftStore::kCapacity * 2];
  int placed_count = 0;
  s_hit_count = 0;

  struct Drawn {
    const Aircraft* ac;
    lv_coord_t x, y;
  };
  static Drawn drawn[AircraftStore::kCapacity];
  int drawn_count = 0;
  int shown = 0;

  for (const Aircraft& ac : s_state.store->all()) {
    const bool focus = ac.hex == s_state.selected_hex || ac.hex == s_state.only_hex;
    if (s_state.only_hex && ac.hex != s_state.only_hex) continue;
    if (!focus && !ac.emergency() && !(s_state.alerts && s_state.alerts->is_active(ac.hex))) {
      if (!st.show_ground && ac.on_ground) continue;
      if (st.mil_only && !ac.military) continue;
      if (st.alt_min_ft > 0 && !ac.on_ground && ac.alt_ft < st.alt_min_ft) continue;
      if (st.alt_max_ft > 0 && ac.alt_ft > st.alt_max_ft) continue;
      if (shown >= st.max_ac) continue;
    }
    double fx, fy;
    proj.to_xy(ac.position_at(now), &fx, &fy);
    const double dx = fx - kScopeCx, dy = fy - kScopeCy;
    if (dx * dx + dy * dy > static_cast<double>(kScopeRadius) * kScopeRadius) continue;
    ++shown;
    drawn[drawn_count++] = {&ac, static_cast<lv_coord_t>(ox + lround(fx)), static_cast<lv_coord_t>(oy + lround(fy))};
  }

  // Tails first, under every symbol.
  const int tail_points = st.trails == Trails::Off ? 0 : st.trails == Trails::Short ? 6 :
                          st.trails == Trails::Medium ? 12 : Aircraft::kTrail;
  for (int i = 0; i < drawn_count; ++i) {
    const Aircraft& ac = *drawn[i].ac;
    const bool tracked = ac.hex == s_state.only_hex;
    const bool selected = ac.hex == s_state.selected_hex;
    const uint32_t rgb = aircraft_colour(ac);
    double px = 0, py = 0;
    bool have = false;
    auto segment = [&](double lat, double lon, lv_coord_t width, lv_opa_t opa) {
      double x, y;
      proj.to_xy({lat, lon}, &x, &y);
      if (have)
        draw_line(ctx, static_cast<lv_coord_t>(ox + lround(px)), static_cast<lv_coord_t>(oy + lround(py)),
                  static_cast<lv_coord_t>(ox + lround(x)), static_cast<lv_coord_t>(oy + lround(y)), rgb, width, opa);
      px = x; py = y; have = true;
    };
    if ((tracked || selected) && s_state.store->focus() == ac.hex) {
      // The whole track we hold for the aircraft in focus.
      for (const TrailPoint& p : s_state.store->focus_track()) segment(p.lat, p.lon, 3, LV_OPA_COVER);
    } else if (tail_points > 0) {
      const int first = ac.trail_len > tail_points ? ac.trail_len - tail_points : 0;
      for (int k = first; k < ac.trail_len; ++k)
        segment(ac.trail[k].lat, ac.trail[k].lon, 2, static_cast<lv_opa_t>(90 + 120 * (k - first + 1) / (ac.trail_len - first)));
    }
    if (have)
      draw_line(ctx, static_cast<lv_coord_t>(ox + lround(px)), static_cast<lv_coord_t>(oy + lround(py)),
                drawn[i].x, drawn[i].y, rgb, (tracked || selected) ? 3 : 2);
    if (tracked && !s_state.store->focus_track().empty()) {
      // Where the track we hold begins.
      const TrailPoint& p0 = s_state.store->focus_track().front();
      double x, y;
      proj.to_xy({p0.lat, p0.lon}, &x, &y);
      draw_circle(ctx, static_cast<lv_coord_t>(ox + lround(x)), static_cast<lv_coord_t>(oy + lround(y)), 4, theme::kText, 2);
    }
  }

  // Symbols, and a box each so labels keep off them.
  for (int i = 0; i < drawn_count; ++i) {
    const Aircraft& ac = *drawn[i].ac;
    const lv_coord_t x = drawn[i].x, y = drawn[i].y;
    const bool alert = s_state.alerts && s_state.alerts->is_active(ac.hex) && ac.military;
    if (alert) {
      draw_circle(ctx, x, y, 22, theme::kAlarm, 2);
      draw_circle(ctx, x, y, 28, theme::kAlarm, 1, LV_OPA_50);
    }
    if (ac.hex == s_state.selected_hex && !s_state.only_hex) draw_circle(ctx, x, y, 18, theme::kSelected, 3);
    radar_draw_glyph(ctx, x, y, ac, 1.0f);
    placed[placed_count++] = {static_cast<lv_coord_t>(x - 12), static_cast<lv_coord_t>(y - 12),
                              static_cast<lv_coord_t>(x + 12), static_cast<lv_coord_t>(y + 12)};
    if (s_hit_count < AircraftStore::kCapacity) s_hits[s_hit_count++] = {ac.hex, static_cast<lv_coord_t>(x - ox), static_cast<lv_coord_t>(y - oy)};
  }

  // Labels: nearest aircraft first, each in the first of eight places that is
  // free; an aircraft with no free place goes without rather than overprint.
  if (st.show_labels) {
    for (int i = 0; i < drawn_count; ++i) {
      const Aircraft& ac = *drawn[i].ac;
      const lv_coord_t x = drawn[i].x, y = drawn[i].y;
      char level[20];
      // The aircraft type instead, when that is asked for and known.
      const bool as_type = st.label_line == LabelLine::Type && ac.type[0] != '\0';
      if (as_type) snprintf(level, sizeof level, "%s", ac.type);
      else fmt::flight_level(ac, st.units, level, sizeof level);
      lv_point_t s1, s2;
      lv_txt_get_size(&s1, ac.label(), theme::font(14), 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
      lv_txt_get_size(&s2, level, theme::font(14), 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
      const lv_coord_t mil_w = ac.military ? 38 : 0;
      const lv_coord_t arrow_w = !as_type && fabsf(ac.vs) >= 150 ? 12 : 0;
      const lv_coord_t w = LV_MAX(s1.x + mil_w, s2.x + arrow_w), h = 34;
      const lv_coord_t gap = 16;
      const lv_point_t offsets[8] = {
          {gap, static_cast<lv_coord_t>(-h / 2)}, {static_cast<lv_coord_t>(-gap - w), static_cast<lv_coord_t>(-h / 2)},
          {static_cast<lv_coord_t>(-w / 2), static_cast<lv_coord_t>(-gap - h)}, {static_cast<lv_coord_t>(-w / 2), gap},
          {gap, static_cast<lv_coord_t>(-gap - h + 6)}, {gap, static_cast<lv_coord_t>(gap - 6)},
          {static_cast<lv_coord_t>(-gap - w), static_cast<lv_coord_t>(-gap - h + 6)}, {static_cast<lv_coord_t>(-gap - w), static_cast<lv_coord_t>(gap - 6)}};
      const bool must = ac.hex == s_state.selected_hex || ac.hex == s_state.only_hex || ac.military || ac.emergency();
      int chosen = -1;
      Box box{};
      for (int o = 0; o < 8 && chosen < 0; ++o) {
        box = {static_cast<lv_coord_t>(x + offsets[o].x - 2), static_cast<lv_coord_t>(y + offsets[o].y - 1),
               static_cast<lv_coord_t>(x + offsets[o].x + w + 2), static_cast<lv_coord_t>(y + offsets[o].y + h + 1)};
        // A label that would run off the scope is no place at all.
        bool free_place = box.x1 >= ox + 2 && box.x2 <= ox + theme::kScopeSize - 2 && box.y1 >= oy + 2 &&
                          box.y2 <= oy + theme::kScopeSize - 2;
        for (int p = 0; p < placed_count && free_place; ++p) {
          // Its own symbol box does not count.
          if (placed[p].x1 == x - 12 && placed[p].y1 == y - 12) continue;
          if (overlaps(box, placed[p])) free_place = false;
        }
        if (free_place) chosen = o;
      }
      if (chosen < 0) {
        if (!must) continue;
        chosen = 0;
        box = {static_cast<lv_coord_t>(x + offsets[0].x - 2), static_cast<lv_coord_t>(y + offsets[0].y - 1),
               static_cast<lv_coord_t>(x + offsets[0].x + w + 2), static_cast<lv_coord_t>(y + offsets[0].y + h + 1)};
        // One that must show and has no free place is at least kept on the scope.
        lv_coord_t dx = 0, dy = 0;
        if (box.x2 > ox + theme::kScopeSize - 2) dx = ox + theme::kScopeSize - 2 - box.x2;
        if (box.x1 + dx < ox + 2) dx = ox + 2 - box.x1;
        if (box.y2 > oy + theme::kScopeSize - 2) dy = oy + theme::kScopeSize - 2 - box.y2;
        if (box.y1 + dy < oy + 2) dy = oy + 2 - box.y1;
        box = {static_cast<lv_coord_t>(box.x1 + dx), static_cast<lv_coord_t>(box.y1 + dy),
               static_cast<lv_coord_t>(box.x2 + dx), static_cast<lv_coord_t>(box.y2 + dy)};
      }
      placed[placed_count++] = box;
      const lv_coord_t lx = box.x1 + 2, ly = box.y1 + 1;
      draw_text(ctx, lx, ly, ac.label(), theme::kText, 14);
      if (ac.military) {
        lv_draw_rect_dsc_t tag;
        lv_draw_rect_dsc_init(&tag);
        tag.bg_color = theme::colour(theme::kMilitary);
        tag.radius = 4;
        lv_area_t area{static_cast<lv_coord_t>(lx + s1.x + 5), ly, static_cast<lv_coord_t>(lx + s1.x + 37), static_cast<lv_coord_t>(ly + 16)};
        lv_draw_rect(ctx, &tag, &area);
        draw_text(ctx, lx + s1.x + 8, ly, "MIL", 0x000000, 14);
      }
      draw_text(ctx, lx, ly + 17, level, theme::kMuted, 14);
      if (arrow_w) {
        const lv_coord_t ax = lx + s2.x + 6, ay = ly + 25;
        const lv_coord_t dir = ac.vs > 0 ? -1 : 1;
        draw_line(ctx, ax, ay - 5 * dir, ax, ay + 5 * dir, theme::kMuted, 1);
        draw_line(ctx, ax, ay + 5 * dir, ax - 3, ay + 2 * dir, theme::kMuted, 1);
        draw_line(ctx, ax, ay + 5 * dir, ax + 3, ay + 2 * dir, theme::kMuted, 1);
      }
    }
  }

  ctx->clip_area = old_clip;
}

void overlay_clicked(lv_event_t* e) {
  lv_obj_t* obj = lv_event_get_target(e);
  lv_indev_t* indev = lv_indev_get_act();
  if (!indev || !s_on_tap) return;
  lv_point_t p;
  lv_indev_get_point(indev, &p);
  p.x -= obj->coords.x1;
  p.y -= obj->coords.y1;
  // The nearest symbol within a fingertip (36 px is about 7 mm on this glass).
  long best = 36L * 36L + 1;
  uint32_t hex = 0;
  for (int i = 0; i < s_hit_count; ++i) {
    const long dx = s_hits[i].x - p.x, dy = s_hits[i].y - p.y;
    const long d = dx * dx + dy * dy;
    if (d < best) { best = d; hex = s_hits[i].hex; }
  }
  s_on_tap(hex);
}

}  // namespace

lv_obj_t* radar_view_create(lv_obj_t* parent, RadarTapHandler on_tap) {
  s_on_tap = on_tap;
  const size_t bytes = static_cast<size_t>(kScopeSize) * kScopeSize * sizeof(lv_color_t);
  // Outside LVGL's pool: 720 KB that never moves. On the panel malloc() of
  // this size comes from PSRAM.
  s_canvas_buf = static_cast<lv_color_t*>(malloc(bytes));
  s_canvas = lv_canvas_create(parent);
  lv_canvas_set_buffer(s_canvas, s_canvas_buf, kScopeSize, kScopeSize, LV_IMG_CF_TRUE_COLOR);
  lv_canvas_fill_bg(s_canvas, theme::colour(theme::kBg), LV_OPA_COVER);
  lv_obj_set_pos(s_canvas, 0, 0);

  s_overlay = lv_obj_create(parent);
  lv_obj_remove_style_all(s_overlay);
  lv_obj_set_size(s_overlay, kScopeSize, kScopeSize);
  lv_obj_set_pos(s_overlay, 0, 0);
  lv_obj_add_flag(s_overlay, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_clear_flag(s_overlay, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_event_cb(s_overlay, overlay_draw, LV_EVENT_DRAW_MAIN, nullptr);
  lv_obj_add_event_cb(s_overlay, overlay_clicked, LV_EVENT_CLICKED, nullptr);
  return s_overlay;
}

void radar_view_update(const RadarState& state) {
  s_state = state;
  if (!state.store || !state.settings) return;
  const Settings& st = *state.settings;
  const geo::LatLon home = state.store->home();
  const uint8_t layers = (st.show_rings ? 1 : 0) | (st.show_coast ? 2 : 0) | (st.show_borders ? 4 : 0) |
                         (st.show_airports ? 8 : 0);
  const BackgroundKey key{state.range_nm, home.lat, home.lon, layers, static_cast<uint8_t>(st.units)};
  if (!(key == s_drawn)) {
    s_drawn = key;
    draw_background();
  }
  lv_obj_invalidate(s_overlay);
}
