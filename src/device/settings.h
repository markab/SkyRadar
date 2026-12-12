// The saved settings: the Settings struct, kept in NVS under "skyradar".
//
// Read once at boot. The UI thread owns the copy and changes it in place; the
// poll task takes its own snapshot (settings_snapshot) so it never reads a
// field half-written. Saving is put off for a moment so a dragged slider is
// one write to flash, not fifty.

#pragma once

#include <stddef.h>

#include "core/settings_model.h"

void settings_begin();

// The live settings. UI thread only.
const Settings& settings_get();
Settings& settings_edit();

// Call after changing anything through settings_edit(): publishes the change to
// the poll task now, and writes it to flash a moment later.
void settings_changed();

// Every pass of the main loop: does the put-off write.
void settings_loop();

// Writes at once. Before a restart.
void settings_flush();

// A consistent copy, for another task.
Settings settings_snapshot();

// A network name from what a person typed: lower case, letters, digits and
// dashes. Returns false when nothing usable is left.
bool settings_clean_hostname(const char* typed, char* out, size_t size);
