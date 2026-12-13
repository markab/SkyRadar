#include "symbols.h"

#include <string.h>

namespace {

const ShapePiece kNarrow[] = {
    {false, 6, {{0.0f, -12.0f}, {1.4f, -9.8f}, {1.4f, 11.0f}, {0.0f, 12.0f}, {-1.4f, 11.0f}, {-1.4f, -9.8f}}},
    {true, 4, {{1.4f, -2.5f}, {11.0f, 3.6f}, {11.0f, 5.6f}, {1.4f, 2.6f}}},
    {true, 4, {{1.4f, 8.0f}, {4.8f, 10.6f}, {4.8f, 12.0f}, {1.0f, 11.0f}}},
    {true, 4, {{4.2f, -2.6f}, {5.8f, -2.6f}, {5.8f, 0.6f}, {4.2f, 0.6f}}},
};
const ShapePiece kWide[] = {
    {false, 6, {{0.0f, -13.0f}, {1.9f, -10.8f}, {1.9f, 12.0f}, {0.0f, 13.0f}, {-1.9f, 12.0f}, {-1.9f, -10.8f}}},
    {true, 4, {{1.9f, -3.5f}, {13.0f, 4.0f}, {13.0f, 6.2f}, {1.9f, 3.0f}}},
    {true, 4, {{1.9f, 8.5f}, {5.6f, 11.0f}, {5.6f, 12.6f}, {1.3f, 11.6f}}},
    {true, 4, {{4.6f, -3.6f}, {6.8f, -3.6f}, {6.8f, 0.4f}, {4.6f, 0.4f}}},
};
const ShapePiece kHeavy[] = {
    {false, 6, {{0.0f, -13.0f}, {2.1f, -10.8f}, {2.1f, 12.0f}, {0.0f, 13.0f}, {-2.1f, 12.0f}, {-2.1f, -10.8f}}},
    {true, 4, {{2.1f, -4.0f}, {13.5f, 3.6f}, {13.5f, 6.0f}, {2.1f, 3.4f}}},
    {true, 4, {{2.1f, 8.5f}, {6.0f, 11.0f}, {6.0f, 12.6f}, {1.4f, 11.6f}}},
    {true, 4, {{4.0f, -4.4f}, {5.8f, -4.4f}, {5.8f, -0.6f}, {4.0f, -0.6f}}},
    {true, 4, {{8.0f, -1.8f}, {9.8f, -1.8f}, {9.8f, 2.0f}, {8.0f, 2.0f}}},
};
const ShapePiece kSmallJet[] = {
    {false, 6, {{0.0f, -11.0f}, {1.2f, -8.8f}, {1.2f, 10.0f}, {0.0f, 11.0f}, {-1.2f, 10.0f}, {-1.2f, -8.8f}}},
    {true, 4, {{1.2f, 0.0f}, {8.5f, 5.0f}, {8.5f, 6.6f}, {1.2f, 4.4f}}},
    {true, 4, {{1.2f, 8.6f}, {4.0f, 10.4f}, {4.0f, 11.6f}, {0.8f, 11.0f}}},
    {true, 4, {{1.6f, 4.6f}, {3.2f, 4.6f}, {3.2f, 8.2f}, {1.6f, 8.2f}}},
};
const ShapePiece kTurboprop[] = {
    {false, 6, {{0.0f, -11.0f}, {1.4f, -8.8f}, {1.4f, 10.4f}, {0.0f, 11.4f}, {-1.4f, 10.4f}, {-1.4f, -8.8f}}},
    {true, 4, {{1.4f, -3.0f}, {11.0f, -2.4f}, {11.0f, 0.2f}, {1.4f, 0.8f}}},
    {true, 4, {{1.4f, 8.0f}, {4.6f, 9.2f}, {4.6f, 11.0f}, {1.0f, 11.0f}}},
    {true, 4, {{4.0f, -5.6f}, {5.8f, -5.6f}, {5.8f, -2.0f}, {4.0f, -2.0f}}},
    {true, 4, {{2.6f, -6.4f}, {7.2f, -6.4f}, {7.2f, -5.7f}, {2.6f, -5.7f}}},
};
const ShapePiece kLight[] = {
    {false, 7, {{0.0f, -8.0f}, {1.3f, -7.0f}, {1.3f, -0.8f}, {0.9f, 9.0f}, {-0.9f, 9.0f}, {-1.3f, -0.8f}, {-1.3f, -7.0f}}},
    {true, 4, {{1.3f, -4.6f}, {10.0f, -4.4f}, {10.0f, -1.2f}, {1.3f, -0.8f}}},
    {true, 4, {{0.9f, 6.5f}, {3.8f, 7.0f}, {3.8f, 9.0f}, {0.9f, 9.0f}}},
};
const ShapePiece kGlider[] = {
    {false, 7, {{0.0f, -8.0f}, {0.9f, -6.5f}, {0.9f, -0.6f}, {0.6f, 9.0f}, {-0.6f, 9.0f}, {-0.9f, -0.6f}, {-0.9f, -6.5f}}},
    {true, 4, {{0.9f, -3.4f}, {14.0f, -2.6f}, {14.0f, -1.4f}, {0.9f, -0.6f}}},
    {true, 4, {{0.6f, 7.4f}, {3.2f, 7.8f}, {3.2f, 9.0f}, {0.6f, 9.0f}}},
};
const ShapePiece kHelicopter[] = {
    {false, 8, {{0.0f, -7.4f}, {2.4f, -5.82f}, {3.4f, -2.0f}, {2.4f, 1.82f}, {0.0f, 3.4f}, {-2.4f, 1.82f}, {-3.4f, -2.0f}, {-2.4f, -5.82f}}},
    {false, 4, {{-0.7f, 2.0f}, {0.7f, 2.0f}, {0.7f, 11.0f}, {-0.7f, 11.0f}}},
    {false, 4, {{-2.6f, 9.6f}, {2.6f, 9.6f}, {2.6f, 10.8f}, {-2.6f, 10.8f}}},
    {false, 4, {{-7.21f, -10.34f}, {8.34f, 5.21f}, {7.21f, 6.34f}, {-8.34f, -9.21f}}},
    {false, 4, {{-8.34f, 5.21f}, {7.21f, -10.34f}, {8.34f, -9.21f}, {-7.21f, 6.34f}}},
};
const ShapePiece kFastJet[] = {
    {false, 7, {{0.0f, -13.0f}, {1.2f, -8.0f}, {1.6f, -3.0f}, {1.6f, 10.8f}, {-1.6f, 10.8f}, {-1.6f, -3.0f}, {-1.2f, -8.0f}}},
    {true, 4, {{1.6f, -3.0f}, {9.5f, 6.5f}, {9.5f, 8.6f}, {1.6f, 8.0f}}},
    {true, 3, {{1.4f, 7.5f}, {4.2f, 11.6f}, {1.2f, 10.8f}}},
};
const ShapePiece kTransport[] = {
    {false, 6, {{0.0f, -11.0f}, {2.0f, -8.8f}, {2.0f, 10.8f}, {0.0f, 11.8f}, {-2.0f, 10.8f}, {-2.0f, -8.8f}}},
    {true, 4, {{2.0f, -3.4f}, {12.5f, -2.0f}, {12.5f, 0.8f}, {2.0f, 1.4f}}},
    {true, 4, {{2.0f, 8.0f}, {6.0f, 9.4f}, {6.0f, 11.4f}, {1.4f, 11.4f}}},
    {true, 4, {{4.0f, -5.8f}, {5.6f, -5.8f}, {5.6f, -2.6f}, {4.0f, -2.6f}}},
    {true, 4, {{8.0f, -5.2f}, {9.6f, -5.2f}, {9.6f, -2.0f}, {8.0f, -2.0f}}},
};
const ShapePiece kBalloon[] = {
    {false, 10, {{0.0f, -11.0f}, {4.41f, -9.47f}, {7.13f, -5.47f}, {7.13f, -0.53f}, {4.41f, 3.47f}, {0.0f, 5.0f}, {-4.41f, 3.47f}, {-7.13f, -0.53f}, {-7.13f, -5.47f}, {-4.41f, -9.47f}}},
    {false, 4, {{-4.5f, 3.5f}, {4.5f, 3.5f}, {1.6f, 8.5f}, {-1.6f, 8.5f}}},
    {false, 4, {{-1.8f, 9.2f}, {1.8f, 9.2f}, {1.8f, 12.0f}, {-1.8f, 12.0f}}},
};
const ShapePiece kVehicle[] = {
    {false, 4, {{-5.0f, -5.0f}, {5.0f, -5.0f}, {5.0f, 5.0f}, {-5.0f, 5.0f}}},
};

const AircraftShapeDef kShapes[] = {
    {nullptr, 0, 1.0f, false},  // Unknown: the dart
    {kNarrow, sizeof(kNarrow) / sizeof(kNarrow[0]), 1.0f, false},
    {kWide, sizeof(kWide) / sizeof(kWide[0]), 1.15f, false},
    {kHeavy, sizeof(kHeavy) / sizeof(kHeavy[0]), 1.25f, false},
    {kSmallJet, sizeof(kSmallJet) / sizeof(kSmallJet[0]), 0.95f, false},
    {kTurboprop, sizeof(kTurboprop) / sizeof(kTurboprop[0]), 1.0f, false},
    {kLight, sizeof(kLight) / sizeof(kLight[0]), 0.95f, false},
    {kGlider, sizeof(kGlider) / sizeof(kGlider[0]), 1.0f, false},
    {kHelicopter, sizeof(kHelicopter) / sizeof(kHelicopter[0]), 1.0f, false},
    {kFastJet, sizeof(kFastJet) / sizeof(kFastJet[0]), 1.0f, false},
    {kTransport, sizeof(kTransport) / sizeof(kTransport[0]), 1.15f, false},
    {kBalloon, sizeof(kBalloon) / sizeof(kBalloon[0]), 1.0f, true},
    {kVehicle, sizeof(kVehicle) / sizeof(kVehicle[0]), 1.0f, true},
};

bool starts(const char* text, const char* prefix) {
  return strncmp(text, prefix, strlen(prefix)) == 0;
}

bool starts_any(const char* text, const char* const* prefixes) {
  for (; *prefixes != nullptr; ++prefixes) {
    if (starts(text, *prefixes)) return true;
  }
  return false;
}

bool is_any(const char* text, const char* const* names) {
  for (; *names != nullptr; ++names) {
    if (strcmp(text, *names) == 0) return true;
  }
  return false;
}

// Type designators, by the first few characters. Exact names are tried first
// where a prefix would catch the wrong aircraft: C17 the transport and C172 the
// Cessna, A10 the jet and A109 the helicopter, SU27 and the SU95 airliner.
const char* const kTypeNarrowExact[] = {"A318", "A319", "SU95", nullptr};
const char* const kTypeTransportExact[] = {"C17", "C5M", "C5", "C2", "C160", "IL76", "AN12", "K35R", "K35E", "E3TF", "E3CF", "P8", "R135", nullptr};
const char* const kTypeTransport[] = {"A400", "C130", "C30J", "KC", "AN22", "AN7", nullptr};
const char* const kTypeFastExact[] = {"A10", "HAR", nullptr};
const char* const kTypeFast[] = {"EUFI", "F35", "F16", "F15", "F18", "F22", "F14", "TOR", "HAWK", "RFAL", "GRIP", "MIR2", "SU", "MG", "T38", "L39", "M346", nullptr};
const char* const kTypeHeavy[] = {"B74", "A38", "A34", "IL96", "A124", "A225", "B52", nullptr};
const char* const kTypeWide[] = {"B77", "B78", "B76", "A33", "A35", "A30", "A31", "MD11", "DC10", "IL86", nullptr};
const char* const kTypeNarrow[] = {"A32", "A2", "B73", "B3", "B75", "BCS", "E19", "E29", "E17", "E75", "MD8", "MD9", "B71", "B72", "B46", "C919", "RJ", "F70", "F100", nullptr};
const char* const kTypeTurboprop[] = {"AT4", "AT7", "DH8", "SF34", "SB20", "JS3", "JS4", "D328", "B190", "SW4", "F50", "F27", "AN2", "L410", "E120", "DHC6", "DHC7", "C208", "BE20", "BE30", "B350", "P180", "SH3", nullptr};
const char* const kTypeSmallJet[] = {"E13", "E14", "E35", "E50", "E55", "E45", "CRJ", "CL3", "CL6", "C25", "C5", "C68", "C70", "C75", "GLF", "GL5", "GL6", "GL7", "GLEX", "G150", "G280", "F2TH", "F900", "FA", "LJ", "H25", "PC24", "BE40", "HDJT", "PRM1", "SF50", "EA50", nullptr};
const char* const kTypeHelicopter[] = {"EC", "AS3", "AS5", "AS6", "H12", "H13", "H14", "H15", "H16", "H17", "H21", "H22", "B06", "B212", "B214", "B222", "B230", "B407", "B412", "B427", "B429", "B430", "B505", "R22", "R44", "R66", "S76", "S92", "S61", "S70", "A109", "A119", "A139", "A169", "A189", "AW", "MD5", "MD6", "LYNX", "EH10", "CH47", "H47", "H60", "H64", "UH", "NH90", "G2CA", "CABR", "EXPL", "BK17", nullptr};
const char* const kTypeGlider[] = {"GLID", "AS2", "ASK", "ASW", "DG", "DISC", "LS", "VENT", "NIMB", "DUOD", "ARCU", "K8", "K21", "JS1", "PEGA", nullptr};
const char* const kTypeLight[] = {"C1", "C2", "C3", "C4", "C72", "C77", "C82", "P28", "PA", "P32", "P46", "DA", "DV", "SR2", "PC12", "PC6", "PC7", "PC9", "PC21", "TBM", "DR", "RV", "G115", "BE3", "BE5", "BE9", "BE7", "M20", "AA5", "AC", "TB", "TOBA", "TAMP", "EV97", "C42", "SIRA", "PIVI", "ULAC", "EUPA", "SLG", "GA8", "T6", "TEX2", "TUCA", "SPIT", "ST75", "DH", "J3", "AUST", "TRIN", nullptr};

}  // namespace

const AircraftShapeDef& aircraft_shape_def(AircraftShape shape) {
  const unsigned index = static_cast<unsigned>(shape);
  return kShapes[index < sizeof(kShapes) / sizeof(kShapes[0]) ? index : 0];
}

AircraftShape aircraft_shape(const char* type, const char* category) {
  if (type == nullptr) type = "";
  if (category == nullptr) category = "";

  // Things on wheels and things that float say so themselves.
  if (strcmp(category, "C1") == 0 || strcmp(category, "C2") == 0 || strcmp(type, "GND") == 0) {
    return AircraftShape::Vehicle;
  }
  if (strcmp(category, "B2") == 0 || strcmp(type, "BALL") == 0) return AircraftShape::Balloon;

  if (type[0] != '\0') {
    if (is_any(type, kTypeNarrowExact)) return AircraftShape::Narrow;
    if (is_any(type, kTypeTransportExact) || starts_any(type, kTypeTransport)) return AircraftShape::Transport;
    if (is_any(type, kTypeFastExact) || starts_any(type, kTypeFast)) return AircraftShape::FastJet;
    if (starts_any(type, kTypeHeavy)) return AircraftShape::Heavy;
    if (starts_any(type, kTypeWide)) return AircraftShape::Wide;
    if (starts_any(type, kTypeTurboprop)) return AircraftShape::Turboprop;
    // A glider's short name is often shared with something else, so the
    // aircraft has to agree, or say nothing.
    if (starts_any(type, kTypeGlider) && (category[0] == '\0' || category[0] == 'B')) {
      return AircraftShape::Glider;
    }
    if (strcmp(category, "A7") == 0 || starts_any(type, kTypeHelicopter)) return AircraftShape::Helicopter;
    if (starts_any(type, kTypeNarrow)) return AircraftShape::Narrow;
    if (starts_any(type, kTypeSmallJet)) return AircraftShape::SmallJet;
    if (starts_any(type, kTypeLight)) return AircraftShape::Light;
  }

  // No type we know: go by what the aircraft says it is.
  if (strcmp(category, "A7") == 0) return AircraftShape::Helicopter;
  if (strcmp(category, "B1") == 0 || strcmp(category, "B4") == 0) return AircraftShape::Glider;
  if (strcmp(category, "A1") == 0) return AircraftShape::Light;
  if (strcmp(category, "A2") == 0) return AircraftShape::SmallJet;
  if (strcmp(category, "A3") == 0) return AircraftShape::Narrow;
  if (strcmp(category, "A4") == 0 || strcmp(category, "A5") == 0) return AircraftShape::Wide;
  if (strcmp(category, "A6") == 0) return AircraftShape::FastJet;
  return AircraftShape::Unknown;
}
