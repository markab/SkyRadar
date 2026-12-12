// Distances, bearings and the scope's projection. Plain maths, no platform.
//
// Units are the aviation ones the feeds use: nautical miles, degrees true.

#pragma once

#include <math.h>

namespace geo {

constexpr double kPi = 3.14159265358979323846;
constexpr double kEarthRadiusNm = 3440.065;
constexpr double kDegToRad = kPi / 180.0;

struct LatLon {
  double lat;
  double lon;
};

// Great-circle distance in nautical miles.
inline double distance_nm(LatLon a, LatLon b) {
  const double dlat = (b.lat - a.lat) * kDegToRad;
  const double dlon = (b.lon - a.lon) * kDegToRad;
  const double s1 = sin(dlat / 2), s2 = sin(dlon / 2);
  const double h = s1 * s1 + cos(a.lat * kDegToRad) * cos(b.lat * kDegToRad) * s2 * s2;
  return 2.0 * kEarthRadiusNm * asin(sqrt(h < 1.0 ? h : 1.0));
}

// Initial bearing from a to b, degrees true, 0..360.
inline double bearing_deg(LatLon a, LatLon b) {
  const double la = a.lat * kDegToRad, lb = b.lat * kDegToRad;
  const double dlon = (b.lon - a.lon) * kDegToRad;
  const double y = sin(dlon) * cos(lb);
  const double x = cos(la) * sin(lb) - sin(la) * cos(lb) * cos(dlon);
  double deg = atan2(y, x) / kDegToRad;
  if (deg < 0) deg += 360.0;
  return deg;
}

// Where you are after flying `nm` on `track_deg` from `from`.
inline LatLon destination(LatLon from, double track_deg, double nm) {
  const double d = nm / kEarthRadiusNm;
  const double t = track_deg * kDegToRad;
  const double la = from.lat * kDegToRad;
  const double lat = asin(sin(la) * cos(d) + cos(la) * sin(d) * cos(t));
  const double lon = from.lon * kDegToRad +
                     atan2(sin(t) * sin(d) * cos(la), cos(d) - sin(la) * sin(lat));
  return {lat / kDegToRad, lon / kDegToRad};
}

// North-up azimuthal equidistant projection about `home`: distance from the
// centre is true distance, direction is true bearing. One function for the
// aircraft and the map, so the two can never disagree.
struct Projection {
  LatLon home;
  double px_per_nm;
  double cx, cy;

  void to_xy(LatLon p, double* x, double* y) const {
    const double d = distance_nm(home, p) * px_per_nm;
    const double b = bearing_deg(home, p) * kDegToRad;
    *x = cx + d * sin(b);
    *y = cy - d * cos(b);
  }
};

// "NW" for 318 degrees. Eight points are enough to say where to look.
inline const char* compass8(double deg) {
  static const char* const names[] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
  int i = static_cast<int>(floor((deg + 22.5) / 45.0)) % 8;
  if (i < 0) i += 8;
  return names[i];
}

}  // namespace geo
