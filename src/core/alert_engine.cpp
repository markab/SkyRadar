#include "alert_engine.h"

#include <algorithm>

namespace {
constexpr uint32_t kForgetMs = 20 * 60 * 1000;  // re-arm after 20 minutes unseen
constexpr float kLeaveFactor = 1.10f;
// A position this old is no longer where the aircraft is. Not too short:
// low military aircraft are often heard in patches, and about one in twenty
// has a position over 20 s old at any moment.
constexpr uint32_t kStaleMs = 45 * 1000;
}  // namespace

AlertEngine::Memory* AlertEngine::remember(uint32_t hex, uint32_t now_ms) {
  for (Memory& m : memory_)
    if (m.hex == hex) { m.seen_ms = now_ms; return &m; }
  memory_.push_back({hex, false, false, 0, 0, 0, now_ms});
  return &memory_.back();
}

bool AlertEngine::is_active(uint32_t hex) const {
  for (const Memory& m : memory_)
    if (m.hex == hex) return (m.mil_inside && m.mil_shown) || m.emerg_code != 0;
  return false;
}

AlertEvent AlertEngine::evaluate(const std::vector<Aircraft>& aircraft, const Settings& settings,
                                 uint32_t now_ms) {
  AlertEvent emergency, military;
  uint32_t active_emerg = 0, active_mil = 0;
  float active_mil_dist = 1e9f;
  const bool seed = !seeded_;

  for (const Aircraft& ac : aircraft) {
    const bool watch_mil = settings.al_mil && ac.military;
    const bool watch_emerg = settings.al_emerg && ac.emergency();
    if (!watch_mil && !watch_emerg) continue;
    Memory* m = remember(ac.hex, now_ms);

    if (watch_emerg) {
      if (m->emerg_code != ac.squawk) {
        m->emerg_code = ac.squawk;
        if (emergency.kind == AlertKind::None) emergency = {AlertKind::Emergency, ac.hex, !seed};
      }
      if (!active_emerg) active_emerg = ac.hex;
    } else {
      m->emerg_code = 0;
    }

    if (watch_mil) {
      const float limit = settings.al_mil_nm == 0 ? 1e9f : static_cast<float>(settings.al_mil_nm);
      // What is heard and what is seen go together: an aircraft whose position
      // has gone stale is not drawn as an alert, so it does not sound as one
      // either. It may still arrive, or repeat, when it is heard from again.
      const bool fresh = now_ms - ac.fix_ms <= kStaleMs;
      const bool inside = m->mil_inside ? ac.dist_nm <= limit * kLeaveFactor : (fresh && ac.dist_nm <= limit);
      if (inside) {
        const bool more = settings.al_repeat_n == 0 || m->mil_repeats < settings.al_repeat_n;
        const bool repeat_due = fresh && settings.al_repeat_s > 0 && m->mil_inside && more &&
                                now_ms - m->mil_last_ms >= settings.al_repeat_s * 1000u;
        if (!m->mil_inside || repeat_due) {
          m->mil_last_ms = now_ms;
          m->mil_repeats = m->mil_inside ? m->mil_repeats + 1 : 0;
          // Nearest first when several arrive in one poll.
          if (military.kind == AlertKind::None) military = {AlertKind::Military, ac.hex, !seed};
        }
        // What is shown clears at the line itself, and when the aircraft has
        // stopped reporting: the margin and the memory are only there to stop
        // it sounding again.
        const bool shown = ac.dist_nm <= limit && fresh;
        if (shown && ac.dist_nm < active_mil_dist) { active_mil_dist = ac.dist_nm; active_mil = ac.hex; }
      }
      m->mil_inside = inside;
      m->mil_shown = inside && ac.dist_nm <= limit && fresh;
    } else {
      m->mil_inside = false;
    }
  }

  // Aircraft that have gone: drop their state so they can alert on a return.
  for (Memory& m : memory_) {
    if (m.seen_ms != now_ms) { m.mil_inside = false; m.emerg_code = 0; }
  }
  memory_.erase(std::remove_if(memory_.begin(), memory_.end(),
                               [&](const Memory& m) { return now_ms - m.seen_ms > kForgetMs; }),
                memory_.end());

  seeded_ = true;
  active_hex_ = active_emerg ? active_emerg : active_mil;
  active_kind_ = active_emerg ? AlertKind::Emergency : (active_mil ? AlertKind::Military : AlertKind::None);
  return emergency.kind != AlertKind::None ? emergency : military;
}
