// Internal to the settings sheet: the look shared by its pages, the widgets
// they are built from, and what one page's file needs from another's. Not for
// use outside src/ui_panel/settings_sheet*.cpp.

#pragma once

#include <lvgl.h>
#include <stddef.h>
#include <stdint.h>

#include "board_config.h"
#include "settings_sheet.h"
#include "ui/theme.h"

// The names SigenStorPanel's sheet uses for its colours, on this panel's theme.
#define PUCK_COLOUR_BG theme::kBg
#define PUCK_COLOUR_TEXT theme::kText
#define PUCK_COLOUR_MUTED theme::kMuted
#define PUCK_COLOUR_TRACK theme::kHairline
#define PUCK_COLOUR_GRID theme::kAccent
#define PUCK_COLOUR_BATTERY theme::kGood
#define PUCK_COLOUR_WARN theme::kWarning
#define PUCK_COLOUR_ALARM theme::kAlarm

// Read across a room is the data screens' job. These are read at arm's length,
// with a finger on the glass, so one size larger than the theme's body text.
#define FONT_CAPTION (&puck_font_18)
#define FONT_HINT (&puck_font_18)
#define FONT_TEXT (&puck_font_20)
#define FONT_ROW (&puck_font_24)
#define FONT_BIG (&puck_font_32)

namespace sheet_kit {

// ------------------------------------------------------------------ layout ---

inline constexpr lv_coord_t SHEET_W = PUCK_LCD_WIDTH;
inline constexpr lv_coord_t SHEET_H = PUCK_LCD_HEIGHT;
inline constexpr lv_coord_t HEADER_H = 84;
inline constexpr lv_coord_t PAGE_PAD_X = 40;
inline constexpr lv_coord_t PAGE_PAD_TOP = 8;
inline constexpr lv_coord_t CARD_GAP = 24;
inline constexpr lv_coord_t CARD_H = 420;
inline constexpr lv_coord_t CARD_PAD = 24;
inline constexpr lv_coord_t RESTART_BAR_H = 52;

// A shade off black, so the sheet reads as something laid over the screens
// rather than as another screen. Cards a step lighter again.
inline constexpr uint32_t COLOUR_SHEET = 0x0E0E10;
inline constexpr uint32_t COLOUR_CARD = 0x1C1C1E;
inline constexpr uint32_t COLOUR_CONTROL = 0x3A3A3C;
// The grid's blue doubles as the one accent for anything you can touch. The data
// screens never put grid blue on a control, so it cannot be mistaken for data.
inline constexpr uint32_t COLOUR_ACCENT = PUCK_COLOUR_GRID;

inline constexpr uint32_t OPEN_MS = 220;
// Left open and untouched, the sheet gets out of the way. A wall display parked
// on its settings is not doing its job.
inline constexpr uint32_t IDLE_CLOSE_MS = 60000;
// How long a "tap again to confirm" button stays armed.
inline constexpr uint32_t CONFIRM_MS = 3000;
// How long a confirmed Install or Restart stays green if nothing takes over the
// screen first. An install waits for the poll task's next turn to begin.
inline constexpr uint32_t ACKNOWLEDGE_MS = 20000;
// Armed is the alarm red; confirmed is the battery green.
inline constexpr uint32_t COLOUR_CONFIRMED = PUCK_COLOUR_BATTERY;

// ----------------------------------------------------------------- widgets ---

lv_obj_t* plain(lv_obj_t* parent);
lv_obj_t* text(lv_obj_t* parent, const lv_font_t* font, uint32_t colour, const char* value);
lv_obj_t* caption(lv_obj_t* parent, const char* value);
lv_obj_t* hint(lv_obj_t* parent, const char* value);
lv_obj_t* card(lv_obj_t* parent, lv_coord_t width, lv_coord_t height);
lv_obj_t* row(lv_obj_t* parent);
lv_obj_t* spacer(lv_obj_t* parent);
lv_obj_t* divider(lv_obj_t* parent);
void keep_gestures(lv_obj_t* obj);
lv_obj_t* slider(lv_obj_t* parent, int32_t min, int32_t max);
lv_obj_t* toggle(lv_obj_t* parent);
void set_checked(lv_obj_t* obj, bool on);
void set_disabled(lv_obj_t* obj, bool disabled);
void set_hidden(lv_obj_t* obj, bool hidden);
lv_obj_t* button(lv_obj_t* parent, const char* label, uint32_t background, uint32_t foreground);
void button_set_text(lv_obj_t* obj, const char* label);
// A page's row of cards, under the tabs.
lv_obj_t* page_body(lv_obj_t* tile);
// A caption above a slider, with the value at the right of the caption line.
lv_obj_t* labelled_slider(lv_obj_t* parent, const char* name, int32_t min, int32_t max,
                          lv_obj_t** value);
lv_obj_t* labelled_toggle(lv_obj_t* parent, const char* name);
lv_obj_t* signal_bars(lv_obj_t* parent);
int bars_for(int8_t rssi);
const char* signal_word(int8_t rssi);
void set_bars(lv_obj_t* bars, int8_t rssi, bool present);
// A full-sheet dimmed layer for a modal to sit on, hidden.
lv_obj_t* modal_backdrop(lv_obj_t* parent);

void format_bytes(char* out, size_t size, uint32_t bytes);
void format_duration(char* out, size_t size, uint32_t seconds);
void format_step(char* out, size_t size, uint32_t seconds);
void format_clock(char* out, size_t size, uint16_t minutes);
int to_percent(uint8_t level);
uint8_t from_percent(int32_t percent);

template <size_t N>
int nearest_step(const uint32_t (&steps)[N], uint32_t value) {
  int best = 0;
  for (size_t i = 0; i < N; ++i) {
    if (steps[i] <= value) {
      best = static_cast<int>(i);
    }
  }
  return best;
}

// ------------------------------------------------------------------ keypad ---

enum class KeypadMode : uint8_t {
  Address,  // digits and points: an IPv4 address
  Decimal,  // a number that may have a fraction
  Signed,   // the same, and may be negative
  Whole,    // digits only
};

// Called on Save. Return false, with a reason in `error`, to keep the pad up.
using KeypadSave = bool (*)(const char* text, char* error, size_t error_size);

void keypad_build(lv_obj_t* parent);
void keypad_open(const char* title, const char* initial, KeypadMode mode, KeypadSave save);
void keypad_close();
bool keypad_is_open();

bool valid_ipv4(const char* value);
// A whole string that is a number within [min, max].
bool parse_number(const char* value, float min, float max, float* out);

// --------------------------------------------- between the sheet's own files ---

// settings_sheet.cpp: what the owner handed settings_sheet_create().
const SheetActions& sheet_actions();

// settings_sheet_sound.cpp: the Sound page.
void sound_build_page(lv_obj_t* tile);
void sound_set(const SheetSound& sound);

// settings_sheet_radar.cpp: the Radar, View, Alerts and Data pages.
void radar_build_page(lv_obj_t* tile);
void view_build_page(lv_obj_t* tile);
void time_zone_build(lv_obj_t* parent);
void alerts_build_page(lv_obj_t* tile);
void data_build_page(lv_obj_t* tile);
void radar_set(const Settings& settings);
// What the Data page shows of the feed: pushed with the device status.
void data_set_feed(bool ever_read, uint32_t age_s, uint32_t failures, const char* provider);
void data_open_latitude();
// The receiver address as it is now, and a new one typed on the keyboard.
// False, with a reason, when what was typed cannot be used.
const char* data_receiver();
bool data_set_receiver(const char* typed, char* error, size_t error_size);
// The same for the name of the place in use.
const char* data_place_name();
bool data_set_place_name(const char* typed, char* error, size_t error_size);

// settings_sheet_licence.cpp: the licence and the credits.
void licence_build_modal(lv_obj_t* root);
void licence_open();
bool licence_modal_open();
void licence_close();

// settings_sheet_crash.cpp: why the panel last started, and the saved crash.
void crash_build_modal(lv_obj_t* root);
void crash_set(const SheetCrash& crash);
const SheetCrash& crash_get();
void crash_open();
bool crash_modal_open();
void crash_close();
// "crash", "power on", "task watchdog": for the Device page's Last restart row.
const char* restart_text(SheetRestart restart);
// The memory lines of the last SheetDevice, for the crash view.
const char* device_memory_report();
// True for a restart nobody asked for.
bool restart_unexpected(SheetRestart restart);
// The RISC-V trap cause in words: "load access fault", "interrupt 7", or "abort"
// for ESP-IDF's panic_abort, which traps on an all-zero illegal instruction.
const char* crash_cause_text(uint32_t mcause, uint32_t mtval, char* out, size_t size);

// ----------------------------------------------------------------- confirm ---

void disarm();
// True on the second tap. The first only arms the button, red. With `done_text`
// the second turns it green, showing `done_text`, until unacknowledge() or
// ACKNOWLEDGE_MS.
bool confirmed(lv_obj_t* obj, const char* armed_text, const char* done_text = nullptr);
// Puts a confirmed button back as it was; nullptr for whichever one it is.
void unacknowledge(lv_obj_t* obj);

}  // namespace sheet_kit
