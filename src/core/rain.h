// Rain radar from RainViewer (rainviewer.com): which map tiles cover the
// picture, how to read them, and where a place falls in them.
//
// RainViewer publishes a world composite of weather radar as web-map tiles,
// free for personal use with its name shown. A tile is a small PNG in which
// the colour says how hard it is raining. Here each is reduced to one byte a
// pixel, a level from 0 (dry) to kRainLevels - 1, and up to nine of them are
// kept side by side as one map.

#pragma once

#include <stddef.h>
#include <stdint.h>

constexpr int kRainTile = 256;         // pixels along a tile's edge
constexpr uint8_t kRainLevels = 5;     // 0 is dry
constexpr uint8_t kRainMaxZoom = 7;    // the closest the free service goes

// The tiles to fetch: `nx` by `ny` of them at `zoom`, from column `x0` and
// row `y0`. A column may run off either edge of the world; it wraps.
struct RainPlan {
  uint8_t zoom = 0;
  int32_t x0 = 0, y0 = 0;
  uint8_t nx = 0, ny = 0;
  bool operator==(const RainPlan& o) const {
    return zoom == o.zoom && x0 == o.x0 && y0 == o.y0 && nx == o.nx && ny == o.ny;
  }
  bool operator!=(const RainPlan& o) const { return !(*this == o); }
};

// The tiles that cover a square picture `half_nm` from its middle to an edge,
// at the closest zoom that needs no more than three by three.
RainPlan rain_plan(double lat, double lon, double half_nm);

// The newest picture RainViewer has: read from its index.
struct RainFrame {
  bool found = false;
  char host[64] = "";
  char path[64] = "";
  uint32_t time = 0;       // when the radars were read, seconds since 1970
};
constexpr const char* kRainIndexUrl = "https://api.rainviewer.com/public/weather-maps.json";
RainFrame rain_parse_index(const char* json, size_t length);
// Tile `ix`, `iy` of the plan, counted from its top left.
void rain_tile_url(const RainFrame& frame, const RainPlan& plan, int ix, int iy, char* out, size_t size);

// How hard it is raining where a tile is this colour.
uint8_t rain_level(uint8_t r, uint8_t g, uint8_t b, uint8_t a);

// The tiles of a plan, read. `levels` is plan.nx * 256 wide and plan.ny * 256 high.
struct RainMap {
  RainPlan plan;
  uint32_t time = 0;         // the frame's
  uint32_t age_s = 0;        // how old the frame was when it was fetched
  uint32_t taken_ms = 0;     // when the UI was handed it, on its own clock
  uint8_t* levels = nullptr;
};
bool rain_map_begin(RainMap* map, const RainPlan& plan);
void rain_map_free(RainMap* map);
// Reads one tile's PNG into its place. False, with the place left dry, when
// it cannot be read.
bool rain_map_add(RainMap* map, int ix, int iy, const uint8_t* png, size_t length);

// Where a place falls in a plan's tiles, in pixels from the top left; it may
// be outside them.
void rain_locate(const RainPlan& plan, double lat, double lon, double* px, double* py);
inline uint8_t rain_at(const RainMap& map, int px, int py) {
  if (map.levels == nullptr || px < 0 || py < 0 || px >= map.plan.nx * kRainTile || py >= map.plan.ny * kRainTile)
    return 0;
  return map.levels[py * map.plan.nx * kRainTile + px];
}

// A PNG of eight-bit RGBA, not interlaced, which is what a tile is: unpacked
// to `width * height * 4` bytes from malloc(), for the caller to free().
uint8_t* png_rgba(const uint8_t* png, size_t length, int* width, int* height);
