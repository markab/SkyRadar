// Joins the settings sheet to the Settings struct, the same way on the panel
// and in the simulator: fills the sheet's pages from the settings, and writes
// what the sheet changes back into them. What only the device can do (WiFi,
// updates, restarting) stays with the owner, who fills those SheetActions in.

#pragma once

#include "core/settings_model.h"
#include "settings_sheet.h"

struct SheetBridgeHost {
  // The settings changed and should be saved and acted on.
  void (*settings_changed)() = nullptr;
  void (*preview_brightness)(uint8_t level) = nullptr;
  // One of the kCue bits, or 0 for the volume blip.
  void (*play_cue)(uint8_t cue) = nullptr;
};

// Fills in the actions the bridge answers itself. Call before
// settings_sheet_create(), then sheet_bridge_push() once it is built.
void sheet_bridge_begin(Settings* settings, const SheetBridgeHost& host, SheetActions* actions);

// Shows the current settings on the sheet. Call after anything outside the
// sheet changes them (the range buttons, a first-boot default).
void sheet_bridge_push();
