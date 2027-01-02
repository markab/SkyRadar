// Every user setting, as plain data. The device loads and saves this through
// NVS (src/device/settings.cpp); the simulator just keeps one in memory.

#pragma once

#include <stdint.h>

enum class Units : uint8_t { Aviation = 0, Metric = 1, Imperial = 2 };
enum class Trails : uint8_t { Off = 0, Short = 1, Medium = 2, Long = 3 };
// The second line of an aircraft's label on the scope.
enum class LabelLine : uint8_t { Level = 0, Type = 1 };
// Local is the owner's own receiver on the home network (readsb, tar1090,
// dump1090), with adsb.fi behind it when the receiver does not answer.
enum class FeedChoice : uint8_t { AdsbFi = 0, Airplanes = 1, Automatic = 2, Local = 3 };

// Bits of Settings::sound_mask.
enum SoundCue : uint8_t {
  kCueStartup = 1 << 0,
  kCueTap = 1 << 1,
  kCueMilitary = 1 << 2,
  kCueEmergency = 1 << 3,
  kCueNewAircraft = 1 << 4,
};

// A named place the radar can be centred on. Six are kept; one is in use.
struct Place {
  char name[11] = "";          // ten characters at most
  bool set = false;
  double lat = 0;
  double lon = 0;
  // The feed read at this place (a FeedChoice): the owner's receiver at home,
  // a public feed elsewhere. kPlaceFeedUnset until one has been stored.
  uint8_t feed = 255;
};
constexpr uint8_t kPlaceCount = 6;
constexpr uint8_t kPlaceFeedUnset = 255;

struct Settings {
  // Display: the same keys and defaults as SigenStorPanel.
  uint8_t bright = 128;        // 0..255 in use: 50%
  uint8_t dim_bright = 51;     // 0..255 dimmed: 20%
  uint16_t dim_s = 30;         // 0 = never
  uint16_t pres_off_s = 120;   // room sensor: off when empty for; 0 = never
  bool off_set = true;         // overnight backlight off
  uint16_t off_start = 22 * 60;  // minutes after midnight
  uint16_t off_end = 7 * 60;
  char tz[40] = "Europe/London";

  // Sound.
  uint8_t snd_vol = 50;        // 0..100, 0 = off
  uint8_t sound_mask = kCueStartup | kCueTap | kCueMilitary | kCueEmergency | kCueNewAircraft;

  // Radar.
  uint16_t range_nm = 100;
  Units units = Units::Aviation;
  bool show_rings = true;
  bool show_sweep = false;
  bool show_coast = true;
  bool show_borders = true;
  bool follow_route = false;   // Follow opens on the whole route, when it is known
  bool show_rain = false;      // rain radar from RainViewer, over the map
  bool map_fill = true;        // the land and the sea in colour, with the coast shown
  bool show_airports = true;
  bool show_bases = false;     // military airfields
  bool show_labels = true;
  LabelLine label_line = LabelLine::Level;
  bool show_ground = false;
  bool symbols_by_type = true;    // an outline for the kind of aircraft, not the plain dart
  Trails trails = Trails::Short;
  int32_t alt_min_ft = 0;      // 0 = no lower limit
  int32_t alt_max_ft = 0;      // 0 = no upper limit
  bool mil_only = false;
  bool mil_first = false;      // military lead the list, after any alert
  uint16_t max_ac = 200;       // the nearest this many are shown; 0 = no limit

  // Alerts.
  bool al_mil = true;
  uint16_t al_mil_nm = 25;     // 0 = anywhere on the radar
  uint16_t al_repeat_s = 15;   // seconds; 0 = once for each aircraft
  uint8_t al_repeat_n = 3;     // how many times it repeats; 0 = for as long as it stays
  bool al_quiet = false;       // alert in the overnight hours too; off, the feed is not read then
  bool al_empty = false;       // the same for a room the sensor finds empty
  bool al_emerg = true;

  // Data.
  // The place in use, copied out of places[place] by places_apply(): what the
  // rest of the firmware reads as the centre of the radar.
  bool has_home = false;
  double home_lat = 0;
  double home_lon = 0;
  Place places[kPlaceCount] = {{"Home", false, 0, 0}};
  uint8_t place = 0;           // which of them is in use
  FeedChoice feed = FeedChoice::Automatic;
  uint16_t poll_s = 10;
  // The receiver's address for FeedChoice::Local: "adsbpi.lan:8080", or a
  // whole path when aircraft.json is somewhere unusual. No "http://".
  char local_host[64] = "";
  bool routes_on = true;
  bool photos_on = true;       // a photograph from planespotters.net when one is opened

  // Device.
  bool updates_auto = false;
  char hostname[32] = "skyradar";
};

// The range steps the - and + buttons walk through.
static constexpr uint16_t kRangeSteps[] = {5, 10, 25, 50, 100, 150, 250};
static constexpr int kRangeStepCount = sizeof(kRangeSteps) / sizeof(kRangeSteps[0]);

// The place in use, written back from the home fields after an edit.
inline void places_store(Settings& s) {
  Place& p = s.places[s.place < kPlaceCount ? s.place : 0];
  p.set = s.has_home;
  p.lat = s.home_lat;
  p.lon = s.home_lon;
  p.feed = static_cast<uint8_t>(s.feed);
}

// Makes the home fields those of the place in use.
inline void places_apply(Settings& s) {
  if (s.place >= kPlaceCount) {
    s.place = 0;
  }
  const Place& p = s.places[s.place];
  s.has_home = p.set;
  s.home_lat = p.set ? p.lat : 0;
  s.home_lon = p.set ? p.lon : 0;
  if (p.feed <= 3) {
    s.feed = static_cast<FeedChoice>(p.feed);
  }
}

// Empties the place in use: no name, no position, and the feed a place that
// is not set starts on.
inline void place_clear(Settings& s) {
  Place& p = s.places[s.place < kPlaceCount ? s.place : 0];
  p.name[0] = '\0';
  p.set = false;
  p.lat = 0;
  p.lon = 0;
  p.feed = static_cast<uint8_t>(FeedChoice::Automatic);
  s.feed = FeedChoice::Automatic;
  s.has_home = false;
  s.home_lat = 0;
  s.home_lon = 0;
}

// Whatever was stored, six usable places. Settings saved before there were
// places hold only a home: it becomes the first place.
inline void places_make_sane(Settings& s) {
  bool any = false;
  for (Place& p : s.places) {
    p.name[sizeof(p.name) - 1] = '\0';
    if (p.lat < -90 || p.lat > 90 || p.lon < -180 || p.lon > 180) {
      p.set = false;
    }
    any = any || p.set;
    // Saved before each place had its own feed: a place that is set takes the
    // one there was, and one that is not starts on Automatic.
    if (p.feed > 3) {
      p.feed = static_cast<uint8_t>(p.set ? s.feed : FeedChoice::Automatic);
    }
  }
  const bool home_ok = s.has_home && s.home_lat >= -90 && s.home_lat <= 90 &&
                       s.home_lon >= -180 && s.home_lon <= 180;
  if (!any && home_ok) {
    s.place = 0;
    s.places[0].set = true;
    s.places[0].lat = s.home_lat;
    s.places[0].lon = s.home_lon;
  }
  places_apply(s);
}

// What a place is called on the screen.
inline const char* place_label(const Settings& s, uint8_t index) {
  static const char* const UNNAMED[kPlaceCount] = {"Place 1", "Place 2", "Place 3",
                                                   "Place 4", "Place 5", "Place 6"};
  const Place& p = s.places[index < kPlaceCount ? index : 0];
  return p.name[0] != '\0' ? p.name : p.set ? UNNAMED[index < kPlaceCount ? index : 0] : "Not set";
}
