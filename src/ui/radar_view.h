// The scope: a north-up plan view centred on home, with range rings, a plain
// map outline (coast, country borders, airports) and the aircraft.
//
// Two layers. The background (rings and map) changes only with the range, home
// or a layer switch, so it is drawn once into a canvas and blitted. The
// aircraft are drawn over it every frame by a draw callback: no object per
// aircraft, so 200 of them cost no LVGL memory.

#pragma once

#include <lvgl.h>
#include <stdint.h>

#include "core/aircraft.h"
#include "core/alert_engine.h"
#include "core/follow.h"
#include "core/rain.h"
#include "core/settings_model.h"

struct RadarState {
  const AircraftStore* store = nullptr;
  const Settings* settings = nullptr;
  const AlertEngine* alerts = nullptr;
  uint16_t range_nm = 50;       // what is drawn now (auto-range may differ from the setting)
  uint32_t selected_hex = 0;    // ringed, with its tail
  uint32_t only_hex = 0;        // tracking: draw this one alone, with its full track
  bool show_alert_ring = false; // the military alert distance, while an alert is up
  uint32_t now_ms = 0;
  // Following one flight anywhere: the scope becomes a map that moves with
  // it, and nothing from the store is drawn. `range_nm` is then the distance
  // from the aircraft to the ring.
  const FlightFollow* follow = nullptr;
  // The whole-route view: the map is held on `centre` and the aircraft moves
  // across it. `range_nm` is then the distance from `centre` to the ring.
  bool fixed_centre = false;
  geo::LatLon centre{0, 0};
  // Rain to lay over the map, or null. `rain_serial` changes when it does.
  const RainMap* rain = nullptr;
  uint32_t rain_serial = 0;
};

typedef void (*RadarTapHandler)(uint32_t hex);  // 0 = tapped empty scope

lv_obj_t* radar_view_create(lv_obj_t* parent, RadarTapHandler on_tap);

// Redraws the background if the range, home or layers changed, and the
// aircraft always. Call a few times a second.
void radar_view_update(const RadarState& state);

// The ring spacing used for a range, for labels elsewhere.
uint16_t radar_ring_step(uint16_t range_nm);

// Draws one aircraft symbol centred at (x, y); shared with the list rows.
void radar_draw_glyph(lv_draw_ctx_t* ctx, lv_coord_t x, lv_coord_t y, const Aircraft& ac,
                      float scale);
