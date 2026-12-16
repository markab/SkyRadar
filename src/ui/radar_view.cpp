#include "radar_view.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <utility>
#include <vector>

#include "core/basemap.h"
#include "core/format.h"
#include "core/symbols.h"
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
  bool map;
  uint32_t rain;
  bool operator==(const BackgroundKey& o) const {
    return range_nm == o.range_nm && lat == o.lat && lon == o.lon && layers == o.layers &&
           units == o.units && map == o.map && rain == o.rain;
  }
};
BackgroundKey s_drawn{0, 0, 0, 0xFF, 0, false, 0};

// The middle of the picture: home, or, on the moving map, a point that keeps
// up with the flight. It moves in steps, so the map is redrawn now and then
// and not for every pixel the aircraft covers.
geo::LatLon s_centre{0, 0};
bool s_map = false;

// Where each drawn aircraft ended up, for taps.
struct Hit {
  uint32_t hex;
  lv_coord_t x, y;
};
Hit s_hits[AircraftStore::kCapacity];
int s_hit_count = 0;

geo::Projection projection(uint16_t range_nm) {
  geo::Projection p;
  p.home = s_centre;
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
  // Near a pole, or with a third of the world in view, longitude rules nothing out.
  const bool any_lon = dlon >= 170 || fabs(home.lat) + dlat >= 88;
  const int turn = 360 * kBasemapScale;
  // A continent's worth of coast needs no more than every few points of it.
  const uint16_t stride = reach_nm >= 3500 ? 6 : reach_nm >= 1800 ? 4 : reach_nm >= 900 ? 2 : 1;

  for (uint32_t r = 0; r < layer.run_count; ++r) {
    const BasemapRun& run = layer.runs[r];
    if (run.max_lat < lo_lat || run.min_lat > hi_lat) continue;
    if (!any_lon) {
      // The box may straddle the date line: try the run a turn either way too.
      bool inside = false;
      for (int k = -1; k <= 1 && !inside; ++k)
        inside = run.max_lon + k * turn >= lo_lon && run.min_lon + k * turn <= hi_lon;
      if (!inside) continue;
    }
    double px = 0, py = 0;
    bool have = false;
    for (uint16_t i = 0; i < run.count; ++i) {
      if (stride > 1 && run.count > 8 && (i % stride) != 0 && i + 1 != run.count) continue;
      const BasemapPoint& pt = layer.points[run.first + i];
      double x, y;
      proj.to_xy({pt.lat / static_cast<double>(kBasemapScale),
                  pt.lon / static_cast<double>(kBasemapScale)}, &x, &y);
      // Points that land on top of the last one drawn add nothing.
      if (have && i + 1 != run.count && fabs(x - px) < 1.5 && fabs(y - py) < 1.5) continue;
      // The land's rings are closed along the date line and at the pole: edges
      // of the data, not of anything.
      if (have && i > 0) {
        const BasemapPoint& before = layer.points[run.first + i - 1];
        const bool seam = abs(pt.lon) >= 180 * kBasemapScale && abs(before.lon) >= 180 * kBasemapScale;
        const bool pole = pt.lat <= -89 * kBasemapScale && before.lat <= -89 * kBasemapScale;
        if ((seam || pole) && stride == 1) {
          px = x; py = y;
          continue;
        }
      }
      // Far round the world the projection tears: no line across the picture.
      if (have && (fabs(x - px) > kScopeSize / 2 || fabs(y - py) > kScopeSize / 2)) {
        px = x; py = y;
        continue;
      }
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

// Shades the land. Each ring of the coast is walked once and the places where
// it crosses a row of pixels are marked in a one-bit mask; sweeping each row
// then switches between sea and land at every mark. Nothing is sorted or
// kept, and a ring that runs far off the picture costs two points for each
// run out of sight, since a straight line stands in for it.
void fill_land(const geo::Projection& proj, double reach_nm, uint32_t rgb) {
  static constexpr int kSize = kScopeSize;
  static constexpr int kRowBytes = (kSize + 7) / 8;
  uint8_t* mask = static_cast<uint8_t*>(calloc(kSize, kRowBytes));
  if (mask == nullptr) return;

  const geo::LatLon home = proj.home;
  // Wider than the lines' box: a run left out here must be clear of the picture.
  const double dlat = reach_nm * 1.3 / 60.0;
  double coslat = cos(home.lat * geo::kDegToRad);
  if (coslat < 0.05) coslat = 0.05;
  const double dlon = dlat / coslat;
  const int lo_lat = static_cast<int>(floor((home.lat - dlat) * kBasemapScale));
  const int hi_lat = static_cast<int>(ceil((home.lat + dlat) * kBasemapScale));
  const int lo_lon = static_cast<int>(floor((home.lon - dlon) * kBasemapScale));
  const int hi_lon = static_cast<int>(ceil((home.lon + dlon) * kBasemapScale));
  const bool any_lon = dlon >= 170 || fabs(home.lat) + dlat >= 88;
  const int turn = 360 * kBasemapScale;
  // The same thinning as the lines, so the shade stops where they are drawn.
  const uint16_t stride = reach_nm >= 3500 ? 6 : reach_nm >= 1800 ? 4 : reach_nm >= 900 ? 2 : 1;
  // Near the far side of the world the projection tears, and a ring that goes
  // there cannot be trusted. It is far out of sight at any range on offer.
  const double too_far_px = 9800.0 * proj.px_per_nm;

  struct Xy { float x, y; };
  static std::vector<Xy> ring_xy;
  const BasemapLayer& layer = basemap_coast;

  for (uint16_t g = 0; g < basemap_land_ring_count; ++g) {
    const BasemapRing& ring = basemap_land_rings[g];
    ring_xy.clear();
    bool seen = false, torn = false;
    for (uint16_t k = 0; k < ring.run_count; ++k) {
      const BasemapRun& run = layer.runs[ring.first_run + k];
      bool inside = !(run.max_lat < lo_lat || run.min_lat > hi_lat);
      if (inside && !any_lon) {
        inside = false;
        for (int t = -1; t <= 1 && !inside; ++t)
          inside = run.max_lon + t * turn >= lo_lon && run.min_lon + t * turn <= hi_lon;
      }
      seen = seen || inside;
      for (uint16_t i = 0; i < run.count; ++i) {
        const bool end = i == 0 || i + 1 == run.count;
        if (!end && !inside) continue;
        if (!end && stride > 1 && run.count > 8 && (i % stride) != 0) continue;
        const BasemapPoint& pt = layer.points[run.first + i];
        double x, y;
        proj.to_xy({pt.lat / static_cast<double>(kBasemapScale),
                    pt.lon / static_cast<double>(kBasemapScale)}, &x, &y);
        if (hypot(x - proj.cx, y - proj.cy) > too_far_px) torn = true;
        ring_xy.push_back({static_cast<float>(x), static_cast<float>(y)});
      }
    }
    if (!seen || torn || ring_xy.size() < 3) continue;

    for (size_t i = 0; i + 1 < ring_xy.size(); ++i) {
      Xy a = ring_xy[i], b = ring_xy[i + 1];
      if (a.y == b.y) continue;
      if (a.y > b.y) std::swap(a, b);
      // Rows whose centre lies between the two ends: the top one counts, the bottom does not.
      int y0 = static_cast<int>(ceilf(a.y - 0.5f));
      int y1 = static_cast<int>(ceilf(b.y - 0.5f)) - 1;
      if (y0 < 0) y0 = 0;
      if (y1 > kSize - 1) y1 = kSize - 1;
      const float slope = (b.x - a.x) / (b.y - a.y);
      for (int y = y0; y <= y1; ++y) {
        const float x = a.x + (y + 0.5f - a.y) * slope;
        if (x > kSize - 0.5f) continue;
        const int col = x <= 0.5f ? 0 : static_cast<int>(ceilf(x - 0.5f));
        mask[y * kRowBytes + (col >> 3)] ^= static_cast<uint8_t>(1u << (col & 7));
      }
    }
  }

  const lv_color_t land = theme::colour(rgb);
  for (int y = 0; y < kSize; ++y) {
    const uint8_t* row = mask + y * kRowBytes;
    lv_color_t* out = s_canvas_buf + y * kSize;
    bool on = false;
    for (int x = 0; x < kSize; ++x) {
      if (row[x >> 3] & (1u << (x & 7))) on = !on;
      if (on) out[x] = land;
    }
  }
  free(mask);
}

// Lays the rain over the map. The rain is a web map and the picture is not, so
// where each pixel falls in it has to be worked out; that is done exactly at
// the corners of a coarse grid and by straight interpolation between them,
// which over a few pixels is the same thing.
void draw_rain(const RainMap& rain, const geo::Projection& proj) {
  static constexpr int kStep = 12;
  static constexpr int kNodes = kScopeSize / kStep + 1;
  struct Node { float x, y; };
  // Twenty kilobytes for a moment: from the heap, not a fixed part of the scarce internal RAM.
  Node (*nodes)[kNodes] = static_cast<Node (*)[kNodes]>(malloc(sizeof(Node) * kNodes * kNodes));
  if (nodes == nullptr) return;
  for (int j = 0; j < kNodes; ++j) {
    for (int i = 0; i < kNodes; ++i) {
      const double east = (i * kStep - proj.cx) / proj.px_per_nm;
      const double north = (proj.cy - j * kStep) / proj.px_per_nm;
      const geo::LatLon at = geo::destination(proj.home, atan2(east, north) / geo::kDegToRad, hypot(east, north));
      double px, py;
      rain_locate(rain.plan, at.lat, at.lon, &px, &py);
      nodes[j][i] = {static_cast<float>(px), static_cast<float>(py)};
    }
  }
  lv_color_t shade[kRainLevels];
  for (uint8_t level = 1; level < kRainLevels; ++level) shade[level] = theme::colour(theme::kRain[level]);
  const float inv = 1.0f / kStep;
  for (int j = 0; j + 1 < kNodes; ++j) {
    for (int i = 0; i + 1 < kNodes; ++i) {
      const Node a = nodes[j][i], b = nodes[j][i + 1], c = nodes[j + 1][i], d = nodes[j + 1][i + 1];
      // A cell torn by the date line: its corners are a world apart.
      if (fabsf(a.x - b.x) > 2000 || fabsf(a.x - c.x) > 2000 || fabsf(a.x - d.x) > 2000) continue;
      for (int v = 0; v < kStep; ++v) {
        const float t = v * inv;
        const float lx = a.x + (c.x - a.x) * t, ly = a.y + (c.y - a.y) * t;
        const float rx = b.x + (d.x - b.x) * t, ry = b.y + (d.y - b.y) * t;
        lv_color_t* out = s_canvas_buf + (j * kStep + v) * kScopeSize + i * kStep;
        for (int u = 0; u < kStep; ++u) {
          const float s = u * inv;
          const uint8_t level = rain_at(rain, static_cast<int>(floorf(lx + (rx - lx) * s)),
                                        static_cast<int>(floorf(ly + (ry - ly) * s)));
          if (level != 0 && level < kRainLevels) out[u] = lv_color_mix(shade[level], out[u], theme::kRainOpa[level]);
        }
      }
    }
  }
  free(nodes);
}

void draw_airports(const geo::Projection& proj, uint16_t range_nm) {
  // Smaller airports only when zoomed in: at 250 nm they would be confetti.
  const bool medium = range_nm <= 100;
  // On the moving map the route's own airports are marked; the rest only close in.
  if (s_map && range_nm > 100) return;
  const double reach = range_nm * (s_map ? 1.5 : 1.05);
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

// Military airfields: a small square and, close in, the name.
void draw_bases(const geo::Projection& proj, uint16_t range_nm) {
  const bool minor = range_nm <= 50;
  const bool names = range_nm <= 100;
  if (s_map && range_nm > 100) return;
  const double reach = range_nm * (s_map ? 1.5 : 1.05);
  const geo::LatLon home = proj.home;
  const double dlat = reach / 60.0;
  struct Box { lv_coord_t x1, y1, x2, y2; };
  static constexpr uint16_t kMostNames = 48;
  Box taken[kMostNames];
  uint16_t placed = 0;
  for (uint16_t i = 0; i < basemap_base_count; ++i) {
    const BasemapBase& base = basemap_bases[i];
    if (base.minor && !minor) continue;
    const double lat = base.lat / static_cast<double>(kBasemapScale);
    if (fabs(lat - home.lat) > dlat) continue;
    const geo::LatLon at{lat, base.lon / static_cast<double>(kBasemapScale)};
    if (geo::distance_nm(home, at) > reach) continue;
    double x, y;
    proj.to_xy(at, &x, &y);
    const lv_coord_t cx = static_cast<lv_coord_t>(lround(x)), cy = static_cast<lv_coord_t>(lround(y));
    canvas_line(cx - 4, cy - 4, cx + 4, cy - 4, theme::kBase, 1);
    canvas_line(cx + 4, cy - 4, cx + 4, cy + 4, theme::kBase, 1);
    canvas_line(cx + 4, cy + 4, cx - 4, cy + 4, theme::kBase, 1);
    canvas_line(cx - 4, cy + 4, cx - 4, cy - 4, theme::kBase, 1);
    if (!names) continue;
    // Bases cluster: a name that would run into one already written is left
    // out, and its square stands for it.
    const Box box{static_cast<lv_coord_t>(cx - 6), static_cast<lv_coord_t>(cy - 9),
                  static_cast<lv_coord_t>(cx + 12 + 8 * static_cast<lv_coord_t>(strlen(base.name))),
                  static_cast<lv_coord_t>(cy + 9)};
    bool clear = true;
    for (uint16_t k = 0; k < placed && clear; ++k)
      clear = box.x2 < taken[k].x1 || box.x1 > taken[k].x2 || box.y2 < taken[k].y1 || box.y1 > taken[k].y2;
    if (!clear) continue;
    if (placed < kMostNames) taken[placed++] = box;
    canvas_text(cx + 9, cy - 8, base.name, theme::kBase, 14, LV_TEXT_ALIGN_LEFT, 220);
  }
}

void draw_background() {
  const Settings& st = *s_state.settings;
  const uint16_t range = s_state.range_nm;
  const geo::Projection proj = projection(range);

  // The map first, so the rings read over it. It runs on into the corners.
  const double reach = range * 1.9;
  const bool shaded = st.show_coast && st.map_fill;
  lv_canvas_fill_bg(s_canvas, theme::colour(shaded ? theme::kSea : theme::kBg), LV_OPA_COVER);
  if (shaded) fill_land(proj, reach, theme::kLand);
  if (s_state.rain != nullptr && s_state.rain->levels != nullptr) draw_rain(*s_state.rain, proj);
  if (st.show_borders) draw_layer(basemap_borders, proj, reach, theme::kBorder);
  if (st.show_coast) draw_layer(basemap_coast, proj, reach, theme::kCoast);
  if (st.show_airports) draw_airports(proj, range);
  if (st.show_bases) draw_bases(proj, range);

  if (s_map) {
    // The moving map has no rings: distance from the aircraft is not the point.
    // One faint circle keeps the scale in view, with north marked on it.
    lv_draw_arc_dsc_t edge;
    lv_draw_arc_dsc_init(&edge);
    edge.color = theme::colour(theme::kRing);
    edge.width = 1;
    lv_canvas_draw_arc(s_canvas, kScopeCx, kScopeCy, kScopeRadius, 0, 360, &edge);
    lv_draw_rect_dsc_t back;
    lv_draw_rect_dsc_init(&back);
    back.bg_color = theme::colour(theme::kBg);
    back.bg_opa = shaded ? LV_OPA_50 : LV_OPA_COVER;
    lv_canvas_draw_rect(s_canvas, kScopeCx - 9, kScopeCy - kScopeRadius + 6, 18, 18, &back);
    canvas_text(kScopeCx - 30, kScopeCy - kScopeRadius + 6, "N", theme::kMuted, 14, LV_TEXT_ALIGN_CENTER, 60);
    lv_obj_invalidate(s_canvas);
    return;
  }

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
    back.bg_opa = shaded ? LV_OPA_50 : LV_OPA_COVER;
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
    back.bg_opa = shaded ? LV_OPA_50 : LV_OPA_COVER;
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

// The radar picture as a list of shapes. Working out where everything goes
// (positions, tails, which labels fit) is done once per update and written
// here; the screen is then painted from the list. LVGL paints in strips of a
// few lines, so the paint handler runs some thirty times for one picture, and
// must not do the working-out each time.
enum class Op : uint8_t { Line, Circle, Rect, Text, Poly };
struct Cmd {
  Op op;
  uint8_t opa;
  uint8_t n;          // points in a polygon; text size
  uint8_t flags;      // line: 1 = dashed
  lv_coord_t width;   // line or ring width; corner radius of a box
  lv_coord_t top, bottom;
  lv_coord_t a[4];
  uint16_t at;        // first point, or where the text starts
  uint32_t rgb;
};
constexpr int kCmdMax = 16384, kPointMax = 32768, kTextMax = 16384;
Cmd* s_cmds = nullptr;
lv_point_t* s_points = nullptr;
char* s_text = nullptr;
int s_cmd_count = 0, s_point_count = 0, s_text_len = 0;
uint32_t s_list_hash = 0;

Cmd* record(Op op, lv_coord_t top, lv_coord_t bottom) {
  if (s_cmds == nullptr || s_cmd_count >= kCmdMax) return nullptr;
  Cmd* c = &s_cmds[s_cmd_count++];
  memset(c, 0, sizeof *c);
  c->op = op;
  c->opa = LV_OPA_COVER;
  c->top = top;
  c->bottom = bottom;
  return c;
}

void record_poly(const lv_point_t* pts, uint8_t count, uint32_t rgb) {
  if (s_points == nullptr || s_point_count + count > kPointMax) return;
  lv_coord_t top = pts[0].y, bottom = pts[0].y;
  for (uint8_t i = 1; i < count; ++i) {
    if (pts[i].y < top) top = pts[i].y;
    if (pts[i].y > bottom) bottom = pts[i].y;
  }
  Cmd* c = record(Op::Poly, top, bottom);
  if (c == nullptr) return;
  c->n = count;
  c->at = static_cast<uint16_t>(s_point_count);
  c->rgb = rgb;
  memcpy(&s_points[s_point_count], pts, count * sizeof(lv_point_t));
  s_point_count += count;
}

void draw_line(lv_draw_ctx_t* ctx, lv_coord_t x1, lv_coord_t y1, lv_coord_t x2, lv_coord_t y2,
               uint32_t rgb, lv_coord_t width, lv_opa_t opa = LV_OPA_COVER, bool dashed = false) {
  if (ctx == nullptr) {
    Cmd* c = record(Op::Line, static_cast<lv_coord_t>(LV_MIN(y1, y2) - width), static_cast<lv_coord_t>(LV_MAX(y1, y2) + width));
    if (c == nullptr) return;
    c->a[0] = x1; c->a[1] = y1; c->a[2] = x2; c->a[3] = y2;
    c->rgb = rgb; c->width = width; c->opa = opa; c->flags = dashed ? 1 : 0;
    return;
  }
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
  if (ctx == nullptr) {
    Cmd* c = record(Op::Circle, static_cast<lv_coord_t>(y - radius - 1), static_cast<lv_coord_t>(y + radius + 1));
    if (c == nullptr) return;
    c->a[0] = x; c->a[1] = y; c->a[2] = radius;
    c->rgb = rgb; c->width = width; c->opa = opa;
    return;
  }
  lv_draw_arc_dsc_t dsc;
  lv_draw_arc_dsc_init(&dsc);
  dsc.color = theme::colour(rgb);
  dsc.width = width;
  dsc.opa = opa;
  lv_point_t c{x, y};
  lv_draw_arc(ctx, &dsc, &c, radius, 0, 360);
}

void draw_text(lv_draw_ctx_t* ctx, lv_coord_t x, lv_coord_t y, const char* text, uint32_t rgb, int px) {
  if (ctx == nullptr) {
    const int len = static_cast<int>(strlen(text)) + 1;
    if (s_text == nullptr || s_text_len + len > kTextMax) return;
    Cmd* c = record(Op::Text, y, static_cast<lv_coord_t>(y + px + 10));
    if (c == nullptr) return;
    c->a[0] = x; c->a[1] = y;
    c->rgb = rgb; c->n = static_cast<uint8_t>(px);
    c->at = static_cast<uint16_t>(s_text_len);
    memcpy(&s_text[s_text_len], text, len);
    s_text_len += len;
    return;
  }
  lv_draw_label_dsc_t dsc;
  lv_draw_label_dsc_init(&dsc);
  dsc.color = theme::colour(rgb);
  dsc.font = theme::font(px);
  lv_area_t area{x, y, static_cast<lv_coord_t>(x + 300), static_cast<lv_coord_t>(y + 40)};
  lv_draw_label(ctx, &dsc, &area, text, nullptr);
}

void draw_box(lv_draw_ctx_t* ctx, lv_coord_t x1, lv_coord_t y1, lv_coord_t x2, lv_coord_t y2, uint32_t rgb,
              lv_coord_t radius, lv_opa_t opa = LV_OPA_COVER) {
  if (ctx == nullptr) {
    Cmd* c = record(Op::Rect, y1, y2);
    if (c == nullptr) return;
    c->a[0] = x1; c->a[1] = y1; c->a[2] = x2; c->a[3] = y2;
    c->rgb = rgb; c->width = radius; c->opa = opa;
    return;
  }
  lv_draw_rect_dsc_t dsc;
  lv_draw_rect_dsc_init(&dsc);
  dsc.bg_color = theme::colour(rgb);
  dsc.bg_opa = opa;
  dsc.radius = radius;
  lv_area_t area{x1, y1, x2, y2};
  lv_draw_rect(ctx, &dsc, &area);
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
  if (ctx == nullptr) { record_poly(out, 3, rgb); return; }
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

namespace {

// An outline from the table: each convex piece turned to the heading and filled.
void draw_shape(lv_draw_ctx_t* ctx, lv_coord_t cx, lv_coord_t cy, const AircraftShapeDef& def, float track,
                float scale, uint32_t rgb) {
  lv_draw_rect_dsc_t dsc;
  lv_draw_rect_dsc_init(&dsc);
  dsc.bg_color = theme::colour(rgb);
  const float turn = def.fixed ? 0 : track;
  const float s = scale * def.size;
  for (uint8_t p = 0; p < def.count; ++p) {
    const ShapePiece& piece = def.pieces[p];
    for (int side = 0; side < (piece.mirror ? 2 : 1); ++side) {
      lv_point_t out[10];
      for (uint8_t i = 0; i < piece.count; ++i) {
        float x, y;
        rotate(turn, (side ? -piece.pts[i][0] : piece.pts[i][0]) * s, piece.pts[i][1] * s, &x, &y);
        out[i].x = static_cast<lv_coord_t>(cx + lroundf(x));
        out[i].y = static_cast<lv_coord_t>(cy + lroundf(y));
      }
      if (ctx == nullptr) record_poly(out, piece.count, rgb);
      else lv_draw_polygon(ctx, &dsc, out, piece.count);
    }
  }
}

}  // namespace

void radar_draw_glyph(lv_draw_ctx_t* ctx, lv_coord_t x, lv_coord_t y, const Aircraft& ac, float scale) {
  const uint32_t rgb = aircraft_colour(ac);
  const float track = ac.track < 0 ? 0 : ac.track;
  if (ac.emergency()) draw_circle(ctx, x, y, static_cast<lv_coord_t>(17 * scale), theme::kEmergency, 2);
  const AircraftShape shape = s_state.settings != nullptr && s_state.settings->symbols_by_type
                                  ? aircraft_shape(ac.type, ac.category) : AircraftShape::Unknown;
  const AircraftShapeDef& def = aircraft_shape_def(shape);
  // Things that hover or drift are drawn whichever way they face; anything else
  // with no heading known stays a dot, so no outline points the wrong way.
  const bool any_heading = def.fixed || shape == AircraftShape::Helicopter;
  if (shape != AircraftShape::Unknown && (ac.track >= 0 || any_heading)) {
    draw_shape(ctx, x, y, def, track, (ac.on_ground && !def.fixed ? 0.75f : 0.95f) * scale, rgb);
  } else if (ac.military) {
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

// A name beside a point on the map, on a dark backing so the coast does not
// run through it.
void map_tag(lv_draw_ctx_t* ctx, lv_coord_t x, lv_coord_t y, const char* text, uint32_t rgb, int px) {
  if (text == nullptr || text[0] == '\0') return;
  lv_point_t size;
  lv_txt_get_size(&size, text, theme::font(px), 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
  draw_box(ctx, static_cast<lv_coord_t>(x - 3), y, static_cast<lv_coord_t>(x + size.x + 3),
           static_cast<lv_coord_t>(y + size.y), theme::kBg, 4, LV_OPA_70);
  draw_text(ctx, x, y, text, rgb, px);
}

// The moving map: the route, the track flown, and the one aircraft.
void map_draw(lv_draw_ctx_t* ctx, lv_coord_t ox, lv_coord_t oy, const geo::Projection& proj, uint32_t now) {
  const FlightFollow* follow = s_state.follow;
  s_hit_count = 0;
  if (follow == nullptr || !follow->has_aircraft()) return;

  // A point on the screen, and whether it is near enough to be drawn to.
  auto place = [&](geo::LatLon at, lv_coord_t* x, lv_coord_t* y) {
    double fx, fy;
    proj.to_xy(at, &fx, &fy);
    const bool near = fx > -1500 && fx < kScopeSize + 1500 && fy > -1500 && fy < kScopeSize + 1500;
    *x = static_cast<lv_coord_t>(ox + lround(near ? fx : 0));
    *y = static_cast<lv_coord_t>(oy + lround(near ? fy : 0));
    return near;
  };
  auto on_screen = [&](lv_coord_t x, lv_coord_t y) {
    return x >= ox && x < ox + kScopeSize && y >= oy && y < oy + kScopeSize;
  };
  // A great circle between two places, in short straight pieces.
  // Only the stretch within a few screens of the middle is worked out, so the
  // dashes stay the same length however long the route is.
  const double reach_nm = 3.0 * kScopeRadius / proj.px_per_nm;
  auto great_circle = [&](geo::LatLon a, geo::LatLon b, uint32_t rgb, lv_coord_t width, bool dashed) {
    const double whole = geo::distance_nm(a, b);
    if (whole < 0.5) return;
    const double bearing = geo::bearing_deg(a, b);
    const double along = geo::distance_nm(a, proj.home);
    const double from_nm = along - reach_nm > 0 ? along - reach_nm : 0;
    const double to_nm = along + reach_nm < whole ? along + reach_nm : whole;
    if (to_nm <= from_nm) return;
    const double total = to_nm - from_nm;
    int pieces = static_cast<int>(total * proj.px_per_nm / 12.0);
    pieces = pieces < 8 ? 8 : pieces > 160 ? 160 : pieces;
    const geo::LatLon first = from_nm > 0 ? geo::destination(a, bearing, from_nm) : a;
    lv_coord_t px = 0, py = 0;
    bool have = place(first, &px, &py);
    for (int i = 1; i <= pieces; ++i) {
      // Every other piece is left out for a dashed line: LVGL only dashes
      // lines that are level or upright.
      const geo::LatLon at = (i == pieces && to_nm >= whole) ? b : geo::destination(a, bearing, from_nm + total * i / pieces);
      lv_coord_t x, y;
      const bool here = place(at, &x, &y);
      if (have && here && (!dashed || (i % 2) == 1) && (on_screen(x, y) || on_screen(px, py)))
        draw_line(ctx, px, py, x, y, rgb, width);
      px = x; py = y; have = here;
    }
  };
  auto airport = [&](geo::LatLon at, const char* code) {
    lv_coord_t x, y;
    if (!place(at, &x, &y) || !on_screen(x, y)) return;
    draw_circle(ctx, x, y, 5, theme::kText, 2);
    map_tag(ctx, x + 10, y - 9, code, theme::kText, 18);
  };

  const FlightFollow::State state = follow->state(now);
  const bool guessed = state == FlightFollow::State::Estimated || state == FlightFollow::State::Arrived ||
                       state == FlightFollow::State::Lost;
  const Aircraft& ac = follow->aircraft();
  const geo::LatLon last{ac.lat, ac.lon};
  const geo::LatLon here = follow->position_at(now);

  // The route: what is planned, under what was flown.
  if (follow->has_from() && follow->has_to()) great_circle(follow->from(), follow->to(), theme::kMuted, 2, true);
  else if (follow->has_to()) great_circle(here, follow->to(), theme::kMuted, 2, true);

  // Home, when it is in the picture.
  if (s_state.store != nullptr) {
    lv_coord_t x, y;
    if (place(s_state.store->home(), &x, &y) && on_screen(x, y)) {
      draw_circle(ctx, x, y, 6, theme::kMuted, 2);
      draw_circle(ctx, x, y, 2, theme::kMuted, 2);
    }
  }

  // The track flown since the flight was found.
  const uint32_t rgb = aircraft_colour(ac);
  lv_coord_t px = 0, py = 0;
  bool have = false;
  for (const TrailPoint& p : follow->track()) {
    lv_coord_t x, y;
    const bool near = place({p.lat, p.lon}, &x, &y);
    if (have && near && (abs(x - px) > 1 || abs(y - py) > 1)) {
      draw_line(ctx, px, py, x, y, rgb, 3);
      px = x; py = y;
    } else if (!have && near) {
      px = x; py = y; have = true;
    }
  }
  lv_coord_t ax, ay;
  place(here, &ax, &ay);
  if (guessed) {
    // From where it was last heard to where it is thought to be.
    great_circle(last, here, rgb, 2, true);
    lv_coord_t lx, ly;
    if (place(last, &lx, &ly) && on_screen(lx, ly)) draw_circle(ctx, lx, ly, 4, rgb, 2);
  } else if (have) {
    draw_line(ctx, px, py, ax, ay, rgb, 3);
  }

  if (follow->has_from()) airport(follow->from(), follow->from_code());
  if (follow->has_to()) airport(follow->to(), follow->to_code());

  // The aircraft. One that is only estimated points along its route and wears
  // a broken ring.
  Aircraft shown = ac;
  if (guessed) {
    if (follow->has_to()) shown.track = static_cast<float>(geo::bearing_deg(here, follow->to()));
    for (int i = 0; i < 12; i += 2) {
      const double a1 = i * geo::kPi / 6, a2 = (i + 1) * geo::kPi / 6;
      draw_line(ctx, static_cast<lv_coord_t>(ax + lround(20 * sin(a1))), static_cast<lv_coord_t>(ay - lround(20 * cos(a1))),
                static_cast<lv_coord_t>(ax + lround(20 * sin(a2))), static_cast<lv_coord_t>(ay - lround(20 * cos(a2))),
                theme::kWarning, 2);
    }
  }
  radar_draw_glyph(ctx, ax, ay, shown, 1.3f);
  map_tag(ctx, ax + 22, ay - 26, ac.label(), theme::kText, 18);
  if (guessed) map_tag(ctx, ax + 22, ay - 6, "estimated", theme::kWarning, 14);
}

bool overlaps(const Box& a, const Box& b) {
  return a.x1 < b.x2 && b.x1 < a.x2 && a.y1 < b.y2 && b.y1 < a.y2;
}

// Works the whole picture out, into the list. Everything is placed as if the
// scope's corner were at 0,0; painting moves it to where the scope is.
void build_list() {
  s_cmd_count = s_point_count = s_text_len = 0;
  s_hit_count = 0;
  if (!s_state.store || !s_state.settings) return;
  lv_draw_ctx_t* const ctx = nullptr;   // a null context records
  const Settings& st = *s_state.settings;
  const lv_coord_t ox = 0, oy = 0;
  const geo::Projection proj = projection(s_state.range_nm);
  const uint32_t now = s_state.now_ms;
  if (s_map) {
    map_draw(ctx, ox, oy, proj, now);
    return;
  }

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
      if (st.max_ac != 0 && shown >= st.max_ac) continue;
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
        draw_box(ctx, static_cast<lv_coord_t>(lx + s1.x + 5), ly, static_cast<lv_coord_t>(lx + s1.x + 37),
                 static_cast<lv_coord_t>(ly + 16), theme::kMilitary, 4);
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
}

uint32_t fnv(uint32_t h, const void* data, size_t bytes) {
  const uint8_t* p = static_cast<const uint8_t*>(data);
  for (size_t i = 0; i < bytes; ++i) h = (h ^ p[i]) * 16777619u;
  return h;
}

// Paints the part of the list that falls in the strip being drawn.
void overlay_draw(lv_event_t* e) {
  lv_obj_t* obj = lv_event_get_target(e);
  lv_draw_ctx_t* ctx = lv_event_get_draw_ctx(e);
  const lv_coord_t ox = obj->coords.x1, oy = obj->coords.y1;
  // Keep everything inside the scope.
  const lv_area_t* old_clip = ctx->clip_area;
  lv_area_t clip;
  lv_area_t scope{ox, oy, static_cast<lv_coord_t>(ox + kScopeSize - 1), static_cast<lv_coord_t>(oy + kScopeSize - 1)};
  if (!_lv_area_intersect(&clip, old_clip, &scope)) return;
  ctx->clip_area = &clip;
  const lv_coord_t top = clip.y1 - oy, bottom = clip.y2 - oy;
  for (int i = 0; i < s_cmd_count; ++i) {
    const Cmd& c = s_cmds[i];
    if (c.bottom < top || c.top > bottom) continue;
    const lv_coord_t x = c.a[0] + ox, y = c.a[1] + oy;
    switch (c.op) {
      case Op::Line:
        draw_line(ctx, x, y, c.a[2] + ox, c.a[3] + oy, c.rgb, c.width, c.opa, c.flags & 1);
        break;
      case Op::Circle:
        draw_circle(ctx, x, y, c.a[2], c.rgb, c.width, c.opa);
        break;
      case Op::Rect:
        draw_box(ctx, x, y, c.a[2] + ox, c.a[3] + oy, c.rgb, c.width, c.opa);
        break;
      case Op::Text:
        draw_text(ctx, x, y, &s_text[c.at], c.rgb, c.n);
        break;
      case Op::Poly: {
        lv_point_t pts[10];
        for (uint8_t k = 0; k < c.n; ++k) {
          pts[k].x = s_points[c.at + k].x + ox;
          pts[k].y = s_points[c.at + k].y + oy;
        }
        lv_draw_rect_dsc_t dsc;
        lv_draw_rect_dsc_init(&dsc);
        dsc.bg_color = theme::colour(c.rgb);
        lv_draw_polygon(ctx, &dsc, pts, c.n);
        break;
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
  // The list of shapes, likewise.
  s_cmds = static_cast<Cmd*>(malloc(sizeof(Cmd) * kCmdMax));
  s_points = static_cast<lv_point_t*>(malloc(sizeof(lv_point_t) * kPointMax));
  s_text = static_cast<char*>(malloc(kTextMax));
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
  const bool map = state.follow != nullptr && state.follow->has_aircraft();
  if (map) {
    // Recentre when the aircraft has moved a few pixels off the middle (or the
    // scale changed), not on every frame.
    const geo::LatLon at = state.follow->position_at(state.now_ms);
    const double drift_px = geo::distance_nm(s_centre, at) * kScopeRadius / state.range_nm;
    if (state.fixed_centre) s_centre = state.centre;
    else if (!s_map || drift_px > 6 || state.range_nm != s_drawn.range_nm) s_centre = at;
  } else {
    s_centre = state.store->home();
  }
  s_map = map;
  const geo::LatLon home = s_centre;
  const uint8_t layers = (st.show_rings ? 1 : 0) | (st.show_coast ? 2 : 0) | (st.show_borders ? 4 : 0) |
                         (st.show_airports ? 8 : 0) | (st.show_bases ? 16 : 0) | (st.map_fill ? 32 : 0);
  const BackgroundKey key{state.range_nm, home.lat, home.lon, layers, static_cast<uint8_t>(st.units), map,
                          state.rain != nullptr ? state.rain_serial : 0};
  bool changed = false;
  if (!(key == s_drawn)) {
    s_drawn = key;
    draw_background();
    changed = true;
  }
  // Repaint only when the picture differs: zoomed out, aircraft move less than
  // a pixel between looks, and most looks find nothing to do.
  build_list();
  uint32_t hash = fnv(2166136261u, s_cmds, sizeof(Cmd) * s_cmd_count);
  hash = fnv(hash, s_points, sizeof(lv_point_t) * s_point_count);
  hash = fnv(hash, s_text, s_text_len);
  if (hash != s_list_hash) changed = true;
  s_list_hash = hash;
  if (changed) lv_obj_invalidate(s_overlay);
}
