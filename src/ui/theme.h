// The look of every screen, in one place. The palette and type sizes are
// SigenStorPanel's, so the two panels read as one family.

#pragma once

#include <lvgl.h>
#include <stdint.h>

namespace theme {

static constexpr uint32_t kBg = 0x000000;
static constexpr uint32_t kSheet = 0x0E0E10;
static constexpr uint32_t kCard = 0x1C1C1E;
static constexpr uint32_t kControl = 0x3A3A3C;
static constexpr uint32_t kHairline = 0x2C2C2E;
static constexpr uint32_t kText = 0xF2F2F7;
static constexpr uint32_t kMuted = 0x8E8E93;
static constexpr uint32_t kAccent = 0x0A84FF;   // anything touchable
static constexpr uint32_t kGood = 0x30D158;
static constexpr uint32_t kWarning = 0xFF9F0A;
static constexpr uint32_t kAlarm = 0xFF453A;
static constexpr uint32_t kBannerInfo = 0x26262A;
static constexpr uint32_t kBannerAmber = 0x2A1F0A;
static constexpr uint32_t kBannerRed = 0x2E0E0E;

// The scope.
static constexpr uint32_t kRing = 0x2C2C2E;
static constexpr uint32_t kCoast = 0x4A4A50;
// The map in colour: dark enough that everything drawn over it reads as before.
static constexpr uint32_t kLand = 0x0E1A11;
static constexpr uint32_t kSea = 0x050E1C;
// Rain, lightest to heaviest, and how solidly each is laid over the map. Kept
// dim and away from the colours aircraft are drawn in.
static constexpr uint32_t kRain[5] = {0, 0x324669, 0x465A87, 0x5F69A0, 0x8778AF};
static constexpr uint8_t kRainOpa[5] = {0, 120, 140, 155, 170};
static constexpr uint32_t kBorder = 0x34343A;
static constexpr uint32_t kAirport = 0x6E6E73;
static constexpr uint32_t kBase = 0x7A4E96;       // military airfields: the military purple, held back

// Aircraft, by altitude. Low is amber, never red: red means an emergency.
static constexpr uint32_t kAltGround = 0x8E8E93;
static constexpr uint32_t kAltLow = 0xFF6A1F;     // below 5,000 ft
static constexpr uint32_t kAltMid = 0xFFD60A;     // below 15,000 ft
static constexpr uint32_t kAltHigh = 0x30D158;    // below 30,000 ft
static constexpr uint32_t kAltCruise = 0x64D2FF;  // 30,000 ft and above
static constexpr uint32_t kMilitary = 0xBF5AF2;
static constexpr uint32_t kEmergency = 0xFF453A;
static constexpr uint32_t kSelected = 0x0A84FF;

inline uint32_t altitude_colour(int32_t alt_ft, bool on_ground) {
  if (on_ground) return kAltGround;
  if (alt_ft < 5000) return kAltLow;
  if (alt_ft < 15000) return kAltMid;
  if (alt_ft < 30000) return kAltHigh;
  return kAltCruise;
}

// Screen geometry: the scope is the left 600 px square, the panel the rest.
static constexpr lv_coord_t kScopeSize = 600;
static constexpr lv_coord_t kScopeCx = 300;
static constexpr lv_coord_t kScopeCy = 300;
static constexpr lv_coord_t kScopeRadius = 288;
static constexpr lv_coord_t kPanelX = 600;
static constexpr lv_coord_t kPanelW = 424;

inline const lv_font_t* font(int px) {
  switch (px) {
    case 14: return &puck_font_14;
    case 18: return &puck_font_18;
    case 20: return &puck_font_20;
    case 24: return &puck_font_24;
    case 28: return &puck_font_28;
    case 32: return &puck_font_32;
    case 48: return &puck_font_48;
    default: return &puck_font_52;
  }
}

inline lv_color_t colour(uint32_t rgb) { return lv_color_hex(rgb); }

}  // namespace theme
