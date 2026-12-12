#include "format.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

namespace fmt {

void thousands(long value, char* out, size_t size) {
  char digits[24];
  const bool negative = value < 0;
  snprintf(digits, sizeof digits, "%ld", negative ? -value : value);
  const size_t n = strlen(digits);
  size_t o = 0;
  if (negative && o + 1 < size) out[o++] = '-';
  for (size_t i = 0; i < n && o + 1 < size; ++i) {
    if (i > 0 && (n - i) % 3 == 0 && o + 2 < size) out[o++] = ',';
    out[o++] = digits[i];
  }
  out[o] = '\0';
}

const char* altitude_unit(Units units) { return units == Units::Metric ? "m" : "ft"; }
const char* distance_unit(Units units) {
  return units == Units::Metric ? "km" : units == Units::Imperial ? "mi" : "nm";
}
const char* speed_unit(Units units) {
  return units == Units::Metric ? "km/h" : units == Units::Imperial ? "mph" : "kt";
}
const char* vertical_unit(Units units) { return units == Units::Metric ? "m/s" : "fpm"; }

void altitude_value(const Aircraft& ac, Units units, char* out, size_t size) {
  if (ac.on_ground) { snprintf(out, size, "Ground"); return; }
  if (ac.alt_ft == kAltUnknown) { snprintf(out, size, "--"); return; }
  const double v = units == Units::Metric ? ac.alt_ft * 0.3048 : ac.alt_ft;
  // To the nearest 100 ft or 10 m: the last digits only flicker.
  const long rounded = units == Units::Metric ? lround(v / 10.0) * 10 : lround(v / 100.0) * 100;
  thousands(rounded, out, size);
}

void altitude(const Aircraft& ac, Units units, char* out, size_t size) {
  char value[16];
  altitude_value(ac, units, value, sizeof value);
  if (ac.on_ground || ac.alt_ft == kAltUnknown) snprintf(out, size, "%s", value);
  else snprintf(out, size, "%s %s", value, altitude_unit(units));
}

void flight_level(const Aircraft& ac, Units units, char* out, size_t size) {
  if (ac.on_ground) { snprintf(out, size, "GND"); return; }
  if (ac.alt_ft == kAltUnknown) { out[0] = '\0'; return; }
  if (units == Units::Metric) { altitude(ac, units, out, size); return; }
  if (ac.alt_ft >= 6000) snprintf(out, size, "FL%03ld", lround(ac.alt_ft / 100.0));
  else altitude(ac, units, out, size);
}

static double convert_distance(float nm, Units units) {
  return units == Units::Metric ? nm * 1.852 : units == Units::Imperial ? nm * 1.15078 : nm;
}

void distance_value(float nm, Units units, char* out, size_t size) {
  const double v = convert_distance(nm, units);
  if (v < 9.95) snprintf(out, size, "%.1f", v);
  else snprintf(out, size, "%ld", lround(v));
}

void distance(float nm, Units units, char* out, size_t size) {
  char value[16];
  distance_value(nm, units, value, sizeof value);
  snprintf(out, size, "%s %s", value, distance_unit(units));
}

void range(uint16_t nm, Units units, char* out, size_t size) {
  snprintf(out, size, "%ld %s", lround(convert_distance(nm, units)), distance_unit(units));
}

void speed_value(float kt, Units units, char* out, size_t size) {
  if (kt < 0) { snprintf(out, size, "--"); return; }
  const double v = units == Units::Metric ? kt * 1.852 : units == Units::Imperial ? kt * 1.15078 : kt;
  snprintf(out, size, "%ld", lround(v));
}

void speed(float kt, Units units, char* out, size_t size) {
  char value[16];
  speed_value(kt, units, value, sizeof value);
  snprintf(out, size, "%s %s", value, speed_unit(units));
}

void vertical(float fpm, Units units, char* out, size_t size) {
  if (fabsf(fpm) < 150) { snprintf(out, size, "Level"); return; }
  if (units == Units::Metric) { snprintf(out, size, "%+.1f", fpm * 0.00508); return; }
  char value[16];
  thousands(lround(fabsf(fpm) / 100.0) * 100, value, sizeof value);
  snprintf(out, size, "%c%s", fpm > 0 ? '+' : '-', value);
}

void squawk(uint16_t code, char* out, size_t size) {
  if (code == kSquawkNone) snprintf(out, size, "----");
  else snprintf(out, size, "%04u", code);
}

}  // namespace fmt
