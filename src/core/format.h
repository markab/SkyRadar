// Numbers as the screen shows them, in the units the owner chose.

#pragma once

#include <stddef.h>

#include "aircraft.h"
#include "settings_model.h"

namespace fmt {

void thousands(long value, char* out, size_t size);               // "11,200"
void altitude(const Aircraft& ac, Units units, char* out, size_t size);  // "11,200 ft" / "Ground"
void flight_level(const Aircraft& ac, Units units, char* out, size_t size);  // "FL112" / "2,300 ft" / "GND"
void distance(float nm, Units units, char* out, size_t size);     // "6.8 nm" / "17 nm"
void distance_value(float nm, Units units, char* out, size_t size);  // "6.8"
const char* distance_unit(Units units);                           // "nm" / "km" / "mi"
void speed(float kt, Units units, char* out, size_t size);        // "312 kt"
void speed_value(float kt, Units units, char* out, size_t size);
const char* speed_unit(Units units);
void vertical(float fpm, Units units, char* out, size_t size);    // "+2,100" / "Level"
const char* vertical_unit(Units units);                           // "fpm" / "m/s"
void altitude_value(const Aircraft& ac, Units units, char* out, size_t size);
const char* altitude_unit(Units units);
void range(uint16_t nm, Units units, char* out, size_t size);     // "50 nm"
void squawk(uint16_t code, char* out, size_t size);               // "2241" / "----"

}  // namespace fmt
