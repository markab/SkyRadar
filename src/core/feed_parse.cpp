#include "feed_parse.h"

#include "plain_text.h"

#include <stdlib.h>
#include <string.h>

#include <ArduinoJson.h>

#ifdef ESP_PLATFORM
#include "esp_heap_caps.h"
#endif

namespace {

// Where a parsed reading is held. A wide range brings 500 aircraft and more,
// and ArduinoJson keeps them in thousands of small blocks; small blocks come
// from the internal RAM by default, which is a few hundred KB that Wi-Fi and
// the display also live in. On the panel they go to the external RAM instead.
class ReadingAllocator : public ArduinoJson::Allocator {
 public:
  void* allocate(size_t size) override {
#ifdef ESP_PLATFORM
    void* block = heap_caps_malloc(size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (block != nullptr) return block;
#endif
    return malloc(size);
  }
  void deallocate(void* block) override { free(block); }
  void* reallocate(void* block, size_t size) override {
#ifdef ESP_PLATFORM
    void* moved = heap_caps_realloc(block, size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (moved != nullptr) return moved;
#endif
    return realloc(block, size);
  }
};
ReadingAllocator s_reading_allocator;

// Copies up to the buffer, dropping the feed's space padding ("BAW117  ").
template <size_t N>
void copy_trimmed(char (&dest)[N], const char* text) {
  dest[0] = '\0';
  if (!text) return;
  while (*text == ' ') ++text;
  size_t n = strlen(text);
  while (n > 0 && text[n - 1] == ' ') --n;
  // The fonts carry ASCII: see plain_text.h.
  plain_text(dest, text, n);
}

}  // namespace

FeedParseResult feed_parse(const char* body, size_t length, std::vector<AircraftFix>* out) {
  FeedParseResult result;

  // Only these keys are kept while parsing; an entry carries about 60 others.
  JsonDocument filter;
  filter["now"] = true;
  for (const char* key : {"ac", "aircraft"}) {
    JsonObject f = filter[key][0].to<JsonObject>();
    for (const char* field : {"hex", "flight", "r", "t", "desc", "category", "lat", "lon", "alt_baro", "alt_geom",
                              "track", "true_heading", "calc_track", "gs", "baro_rate", "geom_rate", "squawk",
                              "dbFlags", "seen_pos", "nav_altitude_mcp"})
      f[field] = true;
  }

  JsonDocument doc(&s_reading_allocator);
  const DeserializationError error =
      deserializeJson(doc, body, length, DeserializationOption::Filter(filter));
  if (error) return result;

  JsonArrayConst list = doc["ac"].as<JsonArrayConst>();
  if (list.isNull()) list = doc["aircraft"].as<JsonArrayConst>();
  if (list.isNull()) return result;

  result.ok = true;
  const double now = doc["now"] | 0.0;
  result.now_s = now > 1e11 ? now / 1000.0 : now;  // adsb.fi sends milliseconds

  for (JsonObjectConst entry : list) {
    ++result.total;
    AircraftFix fix;
    fix.hex = parse_hex(entry["hex"] | "");
    if (fix.hex == 0) continue;
    if (!entry["lat"].is<double>() || !entry["lon"].is<double>()) continue;
    fix.lat = entry["lat"];
    fix.lon = entry["lon"];
    if (fix.lat < -90 || fix.lat > 90 || fix.lon < -180 || fix.lon > 180) continue;
    fix.has_pos = true;

    copy_trimmed(fix.flight, entry["flight"] | "");
    copy_trimmed(fix.reg, entry["r"] | "");
    copy_trimmed(fix.type, entry["t"] | "");
    copy_trimmed(fix.desc, entry["desc"] | "");
    copy_trimmed(fix.category, entry["category"] | "");
    // C1 to C5 are not aircraft: airport vehicles, and masts and other fixed
    // obstacles that broadcast for the benefit of those who are (two sit by
    // Aberdeen, at 800 ft for ever).
    if (fix.category[0] == 'C' && fix.category[1] >= '1' && fix.category[1] <= '5') continue;

    // alt_baro is a number, or the string "ground".
    JsonVariantConst alt = entry["alt_baro"];
    if (alt.is<const char*>()) {
      fix.on_ground = strcmp(alt.as<const char*>(), "ground") == 0;
      fix.alt_ft = 0;
    } else if (alt.is<double>()) {
      fix.alt_ft = static_cast<int32_t>(alt.as<double>());
    } else if (entry["alt_geom"].is<double>()) {
      fix.alt_ft = static_cast<int32_t>(entry["alt_geom"].as<double>());
    }

    if (entry["track"].is<double>()) fix.track = entry["track"];
    else if (entry["true_heading"].is<double>()) fix.track = entry["true_heading"];
    // A receiver that has not heard the heading works one out from the positions.
    else if (entry["calc_track"].is<double>()) fix.track = entry["calc_track"];
    if (entry["gs"].is<double>()) fix.gs = entry["gs"];
    // Sent in steps of 32 ft: 14,000 arrives as 14,016.
    if (entry["nav_altitude_mcp"].is<double>())
      fix.sel_alt_ft = static_cast<int32_t>(lround(entry["nav_altitude_mcp"].as<double>() / 100.0)) * 100;
    if (entry["baro_rate"].is<double>()) fix.vs = entry["baro_rate"];
    else if (entry["geom_rate"].is<double>()) fix.vs = entry["geom_rate"];

    // The squawk is a string of four octal digits; keep it as the number shown.
    const char* squawk = entry["squawk"] | "";
    if (strlen(squawk) == 4) {
      int value = 0;
      bool digits = true;
      for (int i = 0; i < 4; ++i) {
        if (squawk[i] < '0' || squawk[i] > '7') digits = false;
        value = value * 10 + (squawk[i] - '0');
      }
      if (digits) fix.squawk = static_cast<uint16_t>(value);
    }

    fix.military = ((entry["dbFlags"] | 0) & 1) != 0;
    fix.seen_pos = entry["seen_pos"] | 0.0f;
    out->push_back(fix);
    ++result.with_position;
  }
  return result;
}
