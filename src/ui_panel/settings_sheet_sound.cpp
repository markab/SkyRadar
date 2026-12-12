// The Sound page: the volume, and which sounds play.

#include <stdio.h>

#include "settings_sheet_internal.h"

namespace sheet_kit {

namespace {

constexpr int32_t VOLUME_STEP = 5;

SheetSound s_sound;

lv_obj_t* s_volume = nullptr;
lv_obj_t* s_volume_value = nullptr;
lv_obj_t* s_military = nullptr;
lv_obj_t* s_emergency = nullptr;
lv_obj_t* s_boot = nullptr;
lv_obj_t* s_taps = nullptr;
lv_obj_t* s_new_aircraft = nullptr;

struct Switch {
  lv_obj_t** toggle;
  uint8_t cue;
};
const Switch SWITCHES[] = {
    {&s_military, kCueMilitary}, {&s_emergency, kCueEmergency},     {&s_boot, kCueStartup},
    {&s_taps, kCueTap},          {&s_new_aircraft, kCueNewAircraft},
};

void refresh() {
  char line[16];
  if (!lv_obj_has_state(s_volume, LV_STATE_PRESSED)) {
    lv_slider_set_value(s_volume, s_sound.volume / VOLUME_STEP, LV_ANIM_OFF);
  }
  snprintf(line, sizeof(line), s_sound.volume == 0 ? "Off" : "%u%%", s_sound.volume);
  lv_label_set_text(s_volume_value, line);
  for (const Switch& entry : SWITCHES) {
    set_checked(*entry.toggle, (s_sound.on & entry.cue) != 0);
  }
}

void on_volume(lv_event_t* event) {
  s_sound.volume = static_cast<uint8_t>(lv_slider_get_value(s_volume) * VOLUME_STEP);
  if (lv_event_get_code(event) == LV_EVENT_RELEASED) {
    if (sheet_actions().set_sound != nullptr) {
      sheet_actions().set_sound(s_sound);
    }
    if (sheet_actions().preview_sound != nullptr) {
      sheet_actions().preview_sound(0);
    }
  }
  refresh();
}

void on_switch(lv_event_t* event) {
  const auto* entry = static_cast<const Switch*>(lv_event_get_user_data(event));
  const bool on = lv_obj_has_state(*entry->toggle, LV_STATE_CHECKED);
  if (on) {
    s_sound.on |= entry->cue;
  } else {
    s_sound.on &= static_cast<uint8_t>(~entry->cue);
  }
  refresh();
  if (sheet_actions().set_sound != nullptr) {
    sheet_actions().set_sound(s_sound);
  }
  // Switching one on plays it, so what was chosen is heard.
  if (on && sheet_actions().preview_sound != nullptr) {
    sheet_actions().preview_sound(entry->cue);
  }
}

void switch_for(lv_obj_t* parent, const char* name, lv_obj_t** toggle) {
  *toggle = labelled_toggle(parent, name);
  for (const Switch& entry : SWITCHES) {
    if (entry.toggle == toggle) {
      lv_obj_add_event_cb(*toggle, on_switch, LV_EVENT_VALUE_CHANGED,
                          const_cast<Switch*>(&entry));
    }
  }
}

}  // namespace

void sound_build_page(lv_obj_t* tile) {
  lv_obj_t* body = page_body(tile);

  lv_obj_t* left = card(body, 560, CARD_H);
  caption(left, "SPEAKER");
  s_volume = labelled_slider(left, "Volume", 0, 100 / VOLUME_STEP, &s_volume_value);
  lv_obj_add_event_cb(s_volume, on_volume, LV_EVENT_VALUE_CHANGED, nullptr);
  lv_obj_add_event_cb(s_volume, on_volume, LV_EVENT_RELEASED, nullptr);
  divider(left);
  caption(left, "ALERTS");
  switch_for(left, "Military alert", &s_military);
  switch_for(left, "Emergency", &s_emergency);
  hint(left, "Switching one on plays it. What sets an alert off is on the Alerts tab.");

  lv_obj_t* right = card(body, 360, CARD_H);
  caption(right, "PANEL");
  switch_for(right, "When it starts", &s_boot);
  switch_for(right, "Taps", &s_taps);
  divider(right);
  caption(right, "TRAFFIC");
  switch_for(right, "New aircraft", &s_new_aircraft);
  hint(right, "A soft tick each time an aircraft comes on to the radar.");
  spacer(right);
  hint(right, "Silent in the overnight hours, and while the room sensor sees nobody, "
              "unless Alerts says otherwise.");

  refresh();
}

void sound_set(const SheetSound& sound) {
  s_sound = sound;
  if (s_volume != nullptr) {
    refresh();
  }
}

}  // namespace sheet_kit
