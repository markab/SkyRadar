// The board profile: every pin and tunable for the target board.
//
// Adapted from SigenStorPanel (see UPSTREAM.md). Nothing else in the tree
// carries a hardware constant, and nothing else includes a board_*.h profile
// directly: they all include "board_config.h".

#pragma once

#include <lvgl.h>
#include <stdint.h>

// One repo, one version. tools/package_release.sh greps this file for this
// line. Do not change it without the owner's say-so: a bumped version on main
// is what fielded panels install.
#define PUCK_FW_VERSION "0.2.11"

#include "board_crowpanel_90.h"  // Elecrow CrowPanel Advanced 9" ESP32-P4 (1024x600), V1.x
