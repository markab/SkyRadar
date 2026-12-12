// The panel's sounds: short tunes on the I2S amplifier, played by a task of
// their own so nothing waits for a note.

#pragma once

#include <stdint.h>

#include "core/settings_model.h"

void sound_begin();

// Plays one of the kCue sounds, if its switch is on and the volume is not zero.
// Nothing plays while the panel is quiet (overnight, or an empty room) unless
// `even_when_quiet`: an alert the owner asked to hear in quiet hours.
void sound_play(uint8_t cue, bool even_when_quiet = false);

// Plays it whatever the switches say: the sheet letting a choice be heard.
// 0 is the volume slider's blip.
void sound_preview(uint8_t cue);

void sound_set_quiet(bool quiet);
