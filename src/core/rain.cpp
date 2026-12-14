#include "rain.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <ArduinoJson.h>

namespace {

constexpr double kPi = 3.14159265358979323846;

// Web-map tiles: the world as a square, `1 << zoom` tiles along each edge.
double tile_x(double lon, int zoom) { return (lon + 180.0) / 360.0 * (1 << zoom); }
double tile_y(double lat, int zoom) {
  if (lat > 85.0) lat = 85.0;
  if (lat < -85.0) lat = -85.0;
  const double rad = lat * kPi / 180.0;
  return (1.0 - asinh(tan(rad)) / kPi) / 2.0 * (1 << zoom);
}

// ------------------------------------------------------------------ inflate ---
// The "deflate" a PNG is packed with, unpacked a bit at a time. It is slow and
// small, which suits a few kilobytes every ten minutes.

struct Bits {
  const uint8_t* in;
  size_t size, at = 0;
  uint32_t hold = 0;
  int count = 0;
  bool bad = false;

  int take(int need) {
    while (count < need) {
      if (at >= size) { bad = true; return 0; }
      hold |= static_cast<uint32_t>(in[at++]) << count;
      count += 8;
    }
    const int value = static_cast<int>(hold & ((1u << need) - 1));
    hold >>= need;
    count -= need;
    return value;
  }
};

struct Huffman {
  uint16_t count[16];
  uint16_t symbol[288];

  void build(const uint8_t* lengths, int n) {
    memset(count, 0, sizeof count);
    for (int i = 0; i < n; ++i) ++count[lengths[i]];
    count[0] = 0;
    uint16_t offset[16];
    offset[1] = 0;
    for (int len = 1; len < 15; ++len) offset[len + 1] = offset[len] + count[len];
    for (int i = 0; i < n; ++i)
      if (lengths[i] != 0) symbol[offset[lengths[i]]++] = static_cast<uint16_t>(i);
  }

  int decode(Bits& bits) const {
    int code = 0, first = 0, index = 0;
    for (int len = 1; len <= 15; ++len) {
      code |= bits.take(1);
      if (bits.bad) return -1;
      const int n = count[len];
      if (code - n < first) return symbol[index + (code - first)];
      index += n;
      first += n;
      first <<= 1;
      code <<= 1;
    }
    return -1;
  }
};

bool inflate_block(Bits& bits, const Huffman& lit, const Huffman& dist, uint8_t* out, size_t size, size_t* at) {
  static const uint16_t kLenBase[29] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31,
                                        35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
  static const uint8_t kLenExtra[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2,
                                        3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
  static const uint16_t kDistBase[30] = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193,
                                         257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145,
                                         8193, 12289, 16385, 24577};
  static const uint8_t kDistExtra[30] = {0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6,
                                         7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};
  for (;;) {
    const int sym = lit.decode(bits);
    if (sym < 0) return false;
    if (sym < 256) {
      if (*at >= size) return false;
      out[(*at)++] = static_cast<uint8_t>(sym);
    } else if (sym == 256) {
      return true;
    } else {
      const int li = sym - 257;
      if (li >= 29) return false;
      const int len = kLenBase[li] + bits.take(kLenExtra[li]);
      const int di = dist.decode(bits);
      if (di < 0 || di >= 30) return false;
      const size_t back = kDistBase[di] + static_cast<size_t>(bits.take(kDistExtra[di]));
      if (bits.bad || back > *at || *at + len > size) return false;
      for (int i = 0; i < len; ++i, ++*at) out[*at] = out[*at - back];
    }
  }
}

// Unpacks a zlib stream into exactly `size` bytes.
bool inflate_zlib(const uint8_t* in, size_t in_size, uint8_t* out, size_t size) {
  if (in_size < 2 || (in[0] & 0x0F) != 8) return false;
  Bits bits{in + 2, in_size - 2};
  size_t at = 0;
  for (;;) {
    const int last = bits.take(1);
    const int type = bits.take(2);
    if (bits.bad) return false;
    if (type == 0) {
      bits.hold = 0;
      bits.count = 0;
      if (bits.at + 4 > bits.size) return false;
      const size_t len = bits.in[bits.at] | (bits.in[bits.at + 1] << 8);
      bits.at += 4;
      if (bits.at + len > bits.size || at + len > size) return false;
      memcpy(out + at, bits.in + bits.at, len);
      bits.at += len;
      at += len;
    } else if (type == 1) {
      uint8_t lengths[288 + 30];
      for (int i = 0; i < 288; ++i) lengths[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;
      for (int i = 0; i < 30; ++i) lengths[288 + i] = 5;
      Huffman lit, dist;
      lit.build(lengths, 288);
      dist.build(lengths + 288, 30);
      if (!inflate_block(bits, lit, dist, out, size, &at)) return false;
    } else if (type == 2) {
      static const uint8_t kOrder[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
      const int nlit = bits.take(5) + 257;
      const int ndist = bits.take(5) + 1;
      const int ncode = bits.take(4) + 4;
      if (bits.bad || nlit > 286 || ndist > 30) return false;
      uint8_t lengths[288 + 30];
      memset(lengths, 0, sizeof lengths);
      for (int i = 0; i < ncode; ++i) lengths[kOrder[i]] = static_cast<uint8_t>(bits.take(3));
      Huffman code;
      code.build(lengths, 19);
      memset(lengths, 0, sizeof lengths);
      int i = 0;
      while (i < nlit + ndist) {
        const int sym = code.decode(bits);
        if (sym < 0) return false;
        if (sym < 16) {
          lengths[i++] = static_cast<uint8_t>(sym);
          continue;
        }
        uint8_t value = 0;
        int repeat;
        if (sym == 16) {
          if (i == 0) return false;
          value = lengths[i - 1];
          repeat = 3 + bits.take(2);
        } else if (sym == 17) {
          repeat = 3 + bits.take(3);
        } else {
          repeat = 11 + bits.take(7);
        }
        if (bits.bad || i + repeat > nlit + ndist) return false;
        while (repeat-- > 0) lengths[i++] = value;
      }
      uint8_t dist_lengths[30];
      memcpy(dist_lengths, lengths + nlit, static_cast<size_t>(ndist));
      Huffman lit, dist;
      lit.build(lengths, nlit);
      dist.build(dist_lengths, ndist);
      if (!inflate_block(bits, lit, dist, out, size, &at)) return false;
    } else {
      return false;
    }
    if (last) break;
  }
  return at == size;
}

uint32_t be32(const uint8_t* p) {
  return (static_cast<uint32_t>(p[0]) << 24) | (static_cast<uint32_t>(p[1]) << 16) |
         (static_cast<uint32_t>(p[2]) << 8) | p[3];
}

}  // namespace

uint8_t* png_rgba(const uint8_t* png, size_t length, int* width, int* height) {
  static const uint8_t kSignature[8] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
  if (length < 8 + 25 || memcmp(png, kSignature, 8) != 0) return nullptr;
  int w = 0, h = 0;
  // The picture's data may come in several pieces: they are packed as one.
  uint8_t* packed = static_cast<uint8_t*>(malloc(length));
  if (packed == nullptr) return nullptr;
  size_t packed_size = 0;
  bool ok = false;
  for (size_t at = 8; at + 12 <= length;) {
    const uint32_t size = be32(png + at);
    const uint8_t* type = png + at + 4;
    const uint8_t* data = png + at + 8;
    if (size > length || at + 12 + size > length) break;
    if (memcmp(type, "IHDR", 4) == 0 && size >= 13) {
      w = static_cast<int>(be32(data));
      h = static_cast<int>(be32(data + 4));
      // Eight bits a channel, RGBA, not interlaced: anything else is not a tile.
      ok = data[8] == 8 && data[9] == 6 && data[12] == 0 && w > 0 && h > 0 && w <= 1024 && h <= 1024;
      if (!ok) break;
    } else if (memcmp(type, "IDAT", 4) == 0) {
      memcpy(packed + packed_size, data, size);
      packed_size += size;
    } else if (memcmp(type, "IEND", 4) == 0) {
      break;
    }
    at += 12 + size;
  }
  if (!ok || packed_size == 0) {
    free(packed);
    return nullptr;
  }
  const size_t stride = static_cast<size_t>(w) * 4;
  const size_t raw_size = (stride + 1) * static_cast<size_t>(h);
  uint8_t* raw = static_cast<uint8_t*>(malloc(raw_size));
  if (raw == nullptr || !inflate_zlib(packed, packed_size, raw, raw_size)) {
    free(packed);
    free(raw);
    return nullptr;
  }
  free(packed);
  // Each row is stored as its difference from its neighbours, in one of five
  // ways named by its first byte. Undone in place, the rows closing up.
  for (int y = 0; y < h; ++y) {
    const uint8_t filter = raw[static_cast<size_t>(y) * (stride + 1)];
    uint8_t* row = raw + static_cast<size_t>(y) * stride;
    memmove(row, raw + static_cast<size_t>(y) * (stride + 1) + 1, stride);
    const uint8_t* up = y > 0 ? row - stride : nullptr;
    for (size_t i = 0; i < stride; ++i) {
      const int a = i >= 4 ? row[i - 4] : 0;
      const int b = up ? up[i] : 0;
      const int c = (up && i >= 4) ? up[i - 4] : 0;
      int add = 0;
      switch (filter) {
        case 0: break;
        case 1: add = a; break;
        case 2: add = b; break;
        case 3: add = (a + b) / 2; break;
        case 4: {
          const int p = a + b - c;
          const int pa = abs(p - a), pb = abs(p - b), pc = abs(p - c);
          add = (pa <= pb && pa <= pc) ? a : (pb <= pc) ? b : c;
          break;
        }
        default:
          free(raw);
          return nullptr;
      }
      row[i] = static_cast<uint8_t>(row[i] + add);
    }
  }
  *width = w;
  *height = h;
  return raw;
}

RainPlan rain_plan(double lat, double lon, double half_nm) {
  const double dlat = half_nm / 60.0;
  double coslat = cos(lat * kPi / 180.0);
  if (coslat < 0.05) coslat = 0.05;
  double dlon = dlat / coslat;
  if (dlon > 179.0) dlon = 179.0;
  RainPlan plan;
  for (int zoom = kRainMaxZoom; zoom >= 0; --zoom) {
    const int world = 1 << zoom;
    const int x0 = static_cast<int>(floor(tile_x(lon - dlon, zoom)));
    const int x1 = static_cast<int>(floor(tile_x(lon + dlon, zoom)));
    int y0 = static_cast<int>(floor(tile_y(lat + dlat, zoom)));
    int y1 = static_cast<int>(floor(tile_y(lat - dlat, zoom)));
    if (y0 < 0) y0 = 0;
    if (y1 > world - 1) y1 = world - 1;
    int nx = x1 - x0 + 1;
    if (nx > world) nx = world;
    const int ny = y1 - y0 + 1;
    plan.zoom = static_cast<uint8_t>(zoom);
    plan.x0 = nx == world ? 0 : x0;
    plan.y0 = y0;
    plan.nx = static_cast<uint8_t>(nx);
    plan.ny = static_cast<uint8_t>(ny);
    if (nx <= 3 && ny <= 3) break;
  }
  return plan;
}

RainFrame rain_parse_index(const char* json, size_t length) {
  RainFrame frame;
  JsonDocument filter;
  filter["host"] = true;
  filter["radar"]["past"][0]["time"] = true;
  filter["radar"]["past"][0]["path"] = true;
  JsonDocument doc;
  if (deserializeJson(doc, json, length, DeserializationOption::Filter(filter))) return frame;
  const char* host = doc["host"] | "";
  JsonArrayConst past = doc["radar"]["past"];
  if (past.size() == 0) return frame;
  JsonObjectConst last = past[past.size() - 1];
  const char* path = last["path"] | "";
  // Only ever an https address of RainViewer's own and a plain path: these go
  // straight into the address that is fetched.
  if (strncmp(host, "https://", 8) != 0 || strstr(host, "rainviewer.com") == nullptr || path[0] != '/' ||
      strlen(host) >= sizeof(frame.host) || strlen(path) >= sizeof(frame.path))
    return frame;
  for (const char* p = path; *p; ++p) {
    const bool plain = (*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') || (*p >= '0' && *p <= '9') ||
                       *p == '/' || *p == '_' || *p == '-';
    if (!plain) return frame;
  }
  snprintf(frame.host, sizeof(frame.host), "%s", host);
  snprintf(frame.path, sizeof(frame.path), "%s", path);
  frame.time = last["time"] | 0u;
  frame.found = frame.time != 0;
  return frame;
}

void rain_tile_url(const RainFrame& frame, const RainPlan& plan, int ix, int iy, char* out, size_t size) {
  const int world = 1 << plan.zoom;
  const int x = (((plan.x0 + ix) % world) + world) % world;
  // Colour scheme 2, smoothed, snow drawn as rain: the one scheme the free service has.
  snprintf(out, size, "%s%s/%d/%d/%d/%d/2/1_0.png", frame.host, frame.path, kRainTile, plan.zoom, x,
           plan.y0 + iy);
}

// RainViewer's colours: the faintest echoes are a see-through sand, growing
// more solid; then a solid light blue darkening as the rain gets heavier;
// then yellow through red to magenta for the heaviest.
uint8_t rain_level(uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
  if (a < 120) return 0;              // drizzle a radar barely sees, and noise
  if (a < 250) return 1;
  if (r > 150 && r > b) return 4;     // yellow, orange, red
  if (r > 150 && g < 150) return 4;   // magenta
  return g >= 180 ? 2 : 3;            // light blue, then dark
}

bool rain_map_begin(RainMap* map, const RainPlan& plan) {
  rain_map_free(map);
  const size_t bytes = static_cast<size_t>(plan.nx) * plan.ny * kRainTile * kRainTile;
  if (bytes == 0) return false;
  map->levels = static_cast<uint8_t*>(calloc(bytes, 1));
  map->plan = plan;
  return map->levels != nullptr;
}

void rain_map_free(RainMap* map) {
  free(map->levels);
  map->levels = nullptr;
}

bool rain_map_add(RainMap* map, int ix, int iy, const uint8_t* png, size_t length) {
  if (map->levels == nullptr || ix < 0 || iy < 0 || ix >= map->plan.nx || iy >= map->plan.ny) return false;
  int w = 0, h = 0;
  uint8_t* rgba = png_rgba(png, length, &w, &h);
  if (rgba == nullptr) return false;
  const bool fits = w == kRainTile && h == kRainTile;
  if (fits) {
    const int row_px = map->plan.nx * kRainTile;
    for (int y = 0; y < kRainTile; ++y) {
      uint8_t* out = map->levels + (iy * kRainTile + y) * row_px + ix * kRainTile;
      const uint8_t* in = rgba + static_cast<size_t>(y) * kRainTile * 4;
      for (int x = 0; x < kRainTile; ++x, in += 4) out[x] = rain_level(in[0], in[1], in[2], in[3]);
    }
  }
  free(rgba);
  return fits;
}

void rain_locate(const RainPlan& plan, double lat, double lon, double* px, double* py) {
  const double world = static_cast<double>(1 << plan.zoom) * kRainTile;
  double x = tile_x(lon, plan.zoom) * kRainTile - static_cast<double>(plan.x0) * kRainTile;
  // The plan may straddle the date line: the same place, a world either way.
  const double width = plan.nx * kRainTile;
  if (x < 0 && x + world < width) x += world;
  else if (x >= width && x - world >= 0) x -= world;
  *px = x;
  *py = tile_y(lat, plan.zoom) * kRainTile - static_cast<double>(plan.y0) * kRainTile;
}
