// Which outline an aircraft is drawn with when symbols go by type, and the
// outlines themselves. No drawing here: the scope turns these into pixels.
//
// The outlines are our own, drawn for this panel: a handful of convex pieces
// each, in a box about 28 units across with the nose at the top.

#pragma once

#include <stdint.h>

enum class AircraftShape : uint8_t {
  Unknown = 0,   // the plain dart
  Narrow,
  Wide,
  Heavy,
  SmallJet,
  Turboprop,
  Light,
  Glider,
  Helicopter,
  FastJet,
  Transport,
  Balloon,
  Vehicle,
};

// One convex piece of an outline. `mirror` draws it again on the left side.
struct ShapePiece {
  bool mirror;
  uint8_t count;
  float pts[10][2];
};

struct AircraftShapeDef {
  const ShapePiece* pieces;
  uint8_t count;
  float size;    // drawn this much larger or smaller than the rest
  bool fixed;    // does not turn with the heading (a balloon, a vehicle)
};

const AircraftShapeDef& aircraft_shape_def(AircraftShape shape);

// From the ICAO type ("B738") and, failing that, the emitter category the
// aircraft itself sends ("A3"). Either may be empty.
AircraftShape aircraft_shape(const char* type, const char* category);
