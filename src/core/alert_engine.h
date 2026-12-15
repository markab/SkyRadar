// Decides when an aircraft deserves an alert. Pure logic with an injected
// clock, so every rule is exercised by the self-test without a screen.
//
// Rules (docs/PLAN.md section 6):
//  - Military: an aircraft flagged military by the feed comes within the
//    chosen distance (0 = anywhere on the radar). Once per aircraft, or again
//    at the chosen interval while it stays inside, up to the chosen number of
//    times. One that leaves and comes back starts afresh.
//  - Emergency: squawk 7500, 7600 or 7700 anywhere on the radar; once per
//    aircraft and code.
//  - The first poll after a start or a settings change only takes note of who
//    is already there (a "seed"): a panel switched on beside an airbase should
//    not go off at once.
//  - Leaving needs 10 % more distance than entering, so an aircraft flying
//    along the edge does not alert again and again. That margin is for the
//    sound only: the ring and the pinned row clear at the line, and when the
//    aircraft's position is more than 45 s old; while it is that old the alert
//    does not sound again either.

#pragma once

#include <stdint.h>

#include <vector>

#include "aircraft.h"
#include "settings_model.h"

enum class AlertKind : uint8_t { None = 0, Military, Emergency };

struct AlertEvent {
  AlertKind kind = AlertKind::None;
  uint32_t hex = 0;
  bool sound = false;   // false for a seed: show it, but stay quiet
};

class AlertEngine {
 public:
  // Call when the alert settings or home change, or polling resumes after a
  // long gap: the next evaluation is a silent seed.
  void reseed() { seeded_ = false; }

  // Evaluates one poll. Returns the most urgent new event (emergency before
  // military), or kind None.
  AlertEvent evaluate(const std::vector<Aircraft>& aircraft, const Settings& settings,
                      uint32_t now_ms);

  // Aircraft currently in an alert state, for the banner, ring and pinned row.
  // The emergency one first, then the nearest military.
  uint32_t active_hex() const { return active_hex_; }
  AlertKind active_kind() const { return active_kind_; }
  bool is_active(uint32_t hex) const;

 private:
  struct Memory {
    uint32_t hex;
    bool mil_inside;
    bool mil_shown;        // inside the line itself, with a fresh position
    uint32_t mil_last_ms;
    uint8_t mil_repeats;   // repeats already given for this visit
    uint16_t emerg_code;   // the code already alerted for, 0 if none
    uint32_t seen_ms;
  };
  Memory* remember(uint32_t hex, uint32_t now_ms);

  std::vector<Memory> memory_;
  bool seeded_ = false;
  uint32_t active_hex_ = 0;
  AlertKind active_kind_ = AlertKind::None;
};
