// The on-device settings: a sheet that slides up over the radar, with its pages
// side by side. Swipe up (or tap the handle) to open it, left and right between
// its pages, down (or Done) to close it. See docs/PLAN.md.
//
// Ported from SigenStorPanel's settings sheet (see UPSTREAM.md): the Display,
// Sound, WiFi and Device pages work as they do there; Radar, Alerts and Data are
// SkyRadar's own. It knows nothing about NVS,
// WiFi or the poll task: the owner (main.cpp on the device, src/sim/main.cpp in
// the simulator) pushes state in with the settings_sheet_set_*() calls and acts
// on the SheetActions it is handed. That keeps every page renderable in the sim,
// and keeps network work off the LVGL thread: an action only asks for it.

#pragma once

#include <lvgl.h>
#include <stdint.h>

#include "core/settings_model.h"

static constexpr int SHEET_MAX_NETWORKS = 5;
static constexpr int SHEET_MAX_SCAN = 16;
static constexpr int SHEET_TEXT = 64;

enum class SheetPage : uint8_t {
  Display = 0,
  Sound,
  Radar,
  View,
  Alerts,
  Wifi,
  Data,
  Device,
  Count,
};

struct SheetDisplay {
  uint8_t brightness = 120;
  uint8_t dim_brightness = 60;
  uint32_t dim_after_s = 30;  // 0: never dim
  bool screen_off_set = false;
  uint16_t screen_off_start_min = 22 * 60 + 30;
  uint16_t screen_off_end_min = 7 * 60;
  // With a presence sensor: backlight off after nobody is seen for this long.
  uint32_t presence_off_after_s = 300;  // 0: never
};

// The optional mmWave room sensor, as last heard.
struct SheetPresence {
  bool connected = false;
  bool present = false;
  uint32_t empty_for_s = 0;  // how long nobody has been seen
  bool has_distance = false;
  uint16_t distance_cm = 0;
};

struct SheetNetwork {
  char ssid[33] = {};
  int8_t rssi = 0;  // meaningful only when in_range
  bool in_range = false;
};

struct SheetWifi {
  bool connected = false;
  char ssid[33] = {};
  int8_t rssi = 0;
  uint8_t channel = 0;
  char ip[16] = {};
  SheetNetwork saved[SHEET_MAX_NETWORKS];
  uint8_t saved_count = 0;
};

// What a scan found, for the network picker.
struct SheetScanResult {
  char ssid[33] = {};
  int8_t rssi = 0;
  bool secure = false;
  bool saved = false;  // joined without asking for the password again
};

struct SheetScan {
  bool running = false;
  SheetScanResult results[SHEET_MAX_SCAN];
  uint8_t count = 0;
};

enum class SheetJoin : uint8_t {
  Idle,
  Joining,
  Joined,
  Failed,
};

struct SheetJoinStatus {
  SheetJoin state = SheetJoin::Idle;
  char message[SHEET_TEXT] = {};  // why it failed
};

enum class SheetUpdate : uint8_t {
  Idle,
  Checking,
  UpToDate,
  Available,
  Installing,
  Failed,
};

struct SheetDevice {
  char firmware[16] = {};
  char host[40] = {};  // mDNS name, without ".local"
  // A new name is saved but not yet in use: it is registered once, at boot.
  bool host_pending = false;
  char ip[16] = {};
  char mac[18] = {};  // the WiFi MAC, for a router's DHCP reservation or allow list
  uint32_t uptime_s = 0;
  uint32_t internal_free = 0;
  uint32_t internal_largest = 0;  // the number TLS cares about
  // The smallest the largest block has been since start-up: how near internal
  // RAM came to the point where esp-hosted can no longer take a burst.
  uint32_t internal_largest_low = 0;
  uint32_t psram_free = 0;
  uint32_t psram_total = 0;
  int8_t rssi = 0;
  bool wifi_connected = false;
  bool ever_read = false;
  uint32_t last_read_age_s = 0;
  uint32_t failures_in_a_row = 0;
  char last_result[32] = {};
  char feed_name[16] = {};  // which feed answered last
  SheetUpdate update = SheetUpdate::Idle;
  bool auto_check = false;       // check for updates without being asked
  int8_t update_percent = -1;    // while installing; -1 when not known yet
  bool update_writing = false;   // downloaded; writing flash with the screen dark
  char update_version[16] = {};  // the newer version, when there is one
  char update_detail[SHEET_TEXT] = {};
  // Where internal RAM went since start-up, for the crash view: the lowest the
  // largest block fell and when, and what each kind of network job kept.
  char memory[200] = {};
};

// Why the panel last started, from esp_reset_reason(). Only shown, never stored.
enum class SheetRestart : uint8_t {
  Unknown,
  PowerOn,       // the switch, or the supply coming back
  Software,      // asked for: Restart, an install, a change of source
  Crash,         // a panic: a fault, abort() or a failed assert
  TaskWatchdog,  // a task hung for 5 s
  IntWatchdog,   // interrupts held off too long
  Watchdog,      // another watchdog
  PowerDip,      // brownout: the supply sagged
  ResetPin,
  Other,
  LowMemory,     // the panel restarted itself: internal RAM too broken up to connect
};

// The crash saved in flash by the core dump (esp_core_dump_get_summary()). It
// stays until the next crash replaces it, so it may be older than the last
// restart: `restart` says whether this start followed a crash at all. RISC-V
// keeps no backtrace on the device, so the stack's code addresses stand in for
// one, to be looked up on a computer against the build whose `build` this is.
static constexpr int SHEET_CRASH_STACK = 8;
struct SheetCrash {
  SheetRestart restart = SheetRestart::Unknown;
  bool saved = false;       // a core dump is in flash
  bool this_build = false;  // it came from the firmware now running
  char build[17] = {};      // the crashing build's ELF SHA-256, first 16 hex digits
  char task[16] = {};
  uint32_t pc = 0;
  uint32_t ra = 0;
  uint32_t sp = 0;
  uint32_t mcause = 0;
  uint32_t mtval = 0;
  uint32_t stack[SHEET_CRASH_STACK] = {};  // likely return addresses, nearest first
  uint8_t stack_count = 0;
  // The memory record as it stood just before this start (SheetDevice::memory),
  // kept through the restart or crash; empty after a power cut.
  char memory_before[200] = {};
  // What was on the screen and how the radar was set just before this start
  // (app_ui_describe, and the settings page if one was open); as above.
  char view_before[240] = {};
};

// What the Sound page holds: the volume and which cues are on (kCue bits).
struct SheetSound {
  uint8_t volume = 40;  // 0-100; 0 silences everything
  uint8_t on = 0;
};

// What the keyboard can be opened for besides a WiFi password.
enum class SheetEntry : uint8_t {
  DeviceName,
  Receiver,   // the address of the owner's own ADS-B receiver
  PlaceName,  // what the place in use is called
};

// What the sheet asks its owner to do. Each is called on the LVGL thread and
// must return at once: anything slow is handed on to the network task.
struct SheetActions {
  void (*preview_brightness)(uint8_t level) = nullptr;
  void (*set_display)(const SheetDisplay& display) = nullptr;
  void (*set_sound)(const SheetSound& sound) = nullptr;
  // One of the kCue bits, or 0 for the volume slider's blip.
  void (*preview_sound)(uint8_t cue) = nullptr;
  // The Radar, Alerts and Data pages edit a copy of the settings and hand the
  // whole of it back. Only the fields those pages show are changed.
  void (*set_settings)(const Settings& settings) = nullptr;
  void (*forget_network)(const char* ssid) = nullptr;
  void (*start_scan)() = nullptr;
  void (*join_network)(const char* ssid, const char* password) = nullptr;
  bool (*set_device_name)(const char* name, char* error, size_t error_size) = nullptr;
  void (*set_auto_check)(bool enabled) = nullptr;
  void (*check_update)() = nullptr;
  void (*install_update)() = nullptr;
  void (*restart)() = nullptr;
};

// Builds the sheet, hidden, as the topmost child of `parent` (the active
// screen), and listens there for the swipe up that opens it. Call after
// ui_create() so it sits above the data screens and their overlays.
void settings_sheet_create(lv_obj_t* parent, const SheetActions& actions);

void settings_sheet_set_display(const SheetDisplay& display);
void settings_sheet_set_presence(const SheetPresence& presence);
// The settings the Radar, Alerts and Data pages show.
void settings_sheet_set_settings(const Settings& settings);
void settings_sheet_set_sound(const SheetSound& sound);
void settings_sheet_set_wifi(const SheetWifi& wifi);
void settings_sheet_set_device(const SheetDevice& device);
// Once, at start-up: why the panel started and the crash saved in flash.
void settings_sheet_set_crash(const SheetCrash& crash);
void settings_sheet_set_scan(const SheetScan& scan);
void settings_sheet_set_join(const SheetJoinStatus& join);

void settings_sheet_open(SheetPage page, bool animate);
void settings_sheet_close(bool animate);
bool settings_sheet_is_open();
SheetPage settings_sheet_page();

// The latitude keypad, opened as if the field had been tapped. For the sim's
// screenshot pass.
void settings_sheet_show_keypad(bool show);

// Opens the sheet on the WiFi page with the network picker up and a scan
// started. What the panel shows when it has no saved network to join, and what
// "Add a network" does.
void settings_sheet_show_picker();

// The password screen for a network, as if it had been picked. For the sim.
void settings_sheet_show_password(const char* ssid, bool secure);

// Opens the keyboard for a link, address, code or token, as its button would. For the sim.
void settings_sheet_show_entry(SheetEntry entry);
// The Device page's crash view, over whatever page is open.
void settings_sheet_show_crash();
// And its licence view.
void settings_sheet_show_licence();

// Types into the password field and presses Join, as fingers would. For the sim.
void settings_sheet_type_password(const char* text);
void settings_sheet_press_join();

// The sim's physical keyboard: whether a password, link, code or token is being
// typed, and one key into it. Printable ASCII appends, '\b' deletes, '\r' presses
// Join or Save.
bool settings_sheet_typing();
void settings_sheet_type_key(int key);
