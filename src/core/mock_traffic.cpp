#include "mock_traffic.h"

#include <stdio.h>
#include <string.h>

namespace {

struct Cast {
  uint32_t hex;
  const char* flight;
  const char* reg;
  const char* type;
  float brg, dist;      // where it is at t = 0, from home
  float track, gs;
  int32_t alt;
  float vs;
  uint16_t squawk;
  bool military;
  bool ground;
};

// Fiction: plausible callsigns and types, not real flights.
const Cast kCast[] = {
    {0x43C6F1, "RRR4521", "ZM401", "A400", 318, 30.0f, 135, 244, 9000, 0, 4521, true, false},
    {0x4CA1D2, "NJE462K", "CS-DXK", "C56X", 118, 6.8f, 205, 228, 4300, 900, 6341, false, false},
    {0x406B11, "HLE54", "G-HMDX", "EC35", 214, 9.3f, 40, 118, 1200, 0, 20, false, false},
    {0x4007F2, "GBWXA", "G-BWXA", "C172", 262, 12.0f, 85, 98, 2300, 0, 7000, false, false},
    {0x400A17, "BAW117", "G-VIIX", "B772", 350, 17.0f, 275, 312, 11200, 2100, 2241, false, false},
    {0x4070E3, "BAW2743", "G-EUYM", "A320", 162, 19.0f, 215, 356, 16400, 1800, 5433, false, false},
    {0x406A93, "EZY8431", "G-EZWX", "A320", 62, 19.5f, 320, 286, 8400, 1500, 4467, false, false},
    {0x4CAC55, "EZY804", "G-UZHA", "A20N", 84, 24.0f, 260, 0, 0, 0, 1000, false, true},
    {0x3C6589, "DLH903", "D-AIZC", "A320", 48, 41.0f, 250, 248, 5200, -900, 3021, false, false},
    {0x484506, "KLM1007", "PH-BXI", "B738", 28, 30.0f, 255, 262, 7000, -1100, 2205, false, false},
    {0x400F0A, "VIR41", "G-VLUX", "A35K", 300, 38.0f, 280, 420, 24500, 1900, 6274, false, false},
    {0x4CA8B2, "EIN15C", "EI-DEG", "A320", 285, 26.0f, 110, 310, 14600, -1400, 5260, false, false},
    {0x896180, "UAE7", "A6-EUV", "A388", 110, 40.0f, 305, 290, 13800, -1200, 4410, false, false},
    {0x471F8A, "WUK4PL", "G-WUKR", "A21N", 5, 36.0f, 100, 330, 9900, 1600, 3447, false, false},
    {0x406C2D, "EXS71B", "G-JZHL", "B738", 245, 21.0f, 175, 440, 37000, 0, 2032, false, false},
    {0x4D2228, "RYR4TK", "9H-QAB", "B738", 148, 31.0f, 10, 450, 36000, 0, 7621, false, false},
    {0x4952C1, "TAP1356", "CS-TNV", "A320", 192, 40.0f, 20, 410, 25000, -1500, 2264, false, false},
    {0x407B31, "TOM4LG", "G-TUMK", "B38M", 213, 34.0f, 60, 400, 28700, 1700, 6315, false, false},
    {0x471DB8, "LOG58K", "G-LMRC", "AT76", 232, 24.0f, 55, 250, 6800, 1200, 5177, false, false},
    {0xA1F3B0, "AAL50", "N736AT", "B77W", 272, 45.0f, 95, 380, 21000, -1600, 3115, false, false},
    {0x4008C4, "GOSRA", "G-OSRA", "PA28", 135, 44.0f, 290, 105, 1900, 0, 7000, false, false},
};

const MockLookup kLookups[] = {
    {"BAW117", "British Airways", "Boeing 777-200ER", "LHR", "London", "JFK", "New York"},
    {"BAW2743", "British Airways", "Airbus A320", "LGW", "London", "JER", "Jersey"},
    {"EZY8431", "easyJet", "Airbus A320", "LGW", "London", "EDI", "Edinburgh"},
    {"EZY804", "easyJet", "Airbus A320neo", "LGW", "London", "BFS", "Belfast"},
    {"NJE462K", "NetJets Europe", "Cessna Citation XLS", "FAB", "Farnborough", "NCE", "Nice"},
    {"DLH903", "Lufthansa", "Airbus A320", "FRA", "Frankfurt", "LHR", "London"},
    {"KLM1007", "KLM", "Boeing 737-800", "AMS", "Amsterdam", "LHR", "London"},
    {"VIR41", "Virgin Atlantic", "Airbus A350-1000", "LHR", "London", "SFO", "San Francisco"},
    {"EIN15C", "Aer Lingus", "Airbus A320", "DUB", "Dublin", "LHR", "London"},
    {"UAE7", "Emirates", "Airbus A380-800", "DXB", "Dubai", "LHR", "London"},
    {"RRR4521", "Royal Air Force", "Airbus A400M Atlas", "", "", "", ""},
    {"HLE54", "Air ambulance", "Eurocopter EC135", "", "", "", ""},
    {"GBWXA", "Private owner", "Cessna 172", "", "", "", ""},
    {"GOSRA", "Private owner", "Piper PA-28", "", "", "", ""},
    {"AAL50", "American Airlines", "Boeing 777-300ER", "DFW", "Dallas", "LHR", "London"},
    {"RYR4TK", "Ryanair", "Boeing 737-800", "AGP", "Malaga", "STN", "London"},
    {"TAP1356", "TAP Air Portugal", "Airbus A320", "LIS", "Lisbon", "LHR", "London"},
    {"TOM4LG", "TUI Airways", "Boeing 737 MAX 8", "TFS", "Tenerife", "LGW", "London"},
    {"LOG58K", "Loganair", "ATR 72-600", "EXT", "Exeter", "NCL", "Newcastle"},
    {"EXS71B", "Jet2", "Boeing 737-800", "MAN", "Manchester", "ALC", "Alicante"},
    {"WUK4PL", "Wizz Air UK", "Airbus A321neo", "LTN", "London", "TLV", "Tel Aviv"},
};

}  // namespace

void mock_traffic(geo::LatLon home, double elapsed_s, const MockOptions& options,
                  std::vector<AircraftFix>* out) {
  for (const Cast& c : kCast) {
    AircraftFix fix;
    fix.hex = c.hex;
    snprintf(fix.flight, sizeof fix.flight, "%s", c.flight);
    snprintf(fix.reg, sizeof fix.reg, "%s", c.reg);
    snprintf(fix.type, sizeof fix.type, "%s", c.type);
    const geo::LatLon start = geo::destination(home, c.brg, c.dist);
    const geo::LatLon now = geo::destination(start, c.track, c.gs * elapsed_s / 3600.0);
    fix.lat = now.lat;
    fix.lon = now.lon;
    fix.has_pos = true;
    fix.on_ground = c.ground;
    long alt = c.alt + static_cast<long>(c.vs * elapsed_s / 60.0);
    if (alt < 1500 && !c.ground) alt = 1500;
    if (alt > 39000) alt = 39000;
    fix.alt_ft = static_cast<int32_t>(alt);
    fix.track = c.track;
    fix.gs = c.gs;
    fix.vs = (alt == 1500 || alt == 39000) ? 0 : c.vs;
    fix.squawk = c.squawk;
    // Airliners say where they are going next; light aircraft do not.
    if (!c.ground && c.gs > 200)
      fix.sel_alt_ft = fix.vs > 0 ? (alt / 4000 + 1) * 4000 : fix.vs < 0 ? (alt > 4000 ? (alt - 1000) / 3000 * 3000 : 3000) : (alt + 50) / 100 * 100;
    fix.military = c.military;
    fix.seen_pos = 0.3f;
    if (options.emergency && c.hex == 0x471DB8) fix.squawk = 7700;
    out->push_back(fix);
  }
}

const MockLookup* mock_lookup(const char* flight) {
  for (const MockLookup& l : kLookups)
    if (strcmp(l.flight, flight) == 0) return &l;
  return nullptr;
}
