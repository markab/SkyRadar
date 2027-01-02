// Why the panel last started, and the crash the core dump left in flash, for the
// settings sheet's Device page. Panel only.
//
// A panel on the wall has no serial port to read, and the startup chime is the
// only sign it restarted. The core dump (CONFIG_ESP_COREDUMP_ENABLE_TO_FLASH, in
// the coredump partition) survives the restart and every later one until the
// next crash, so the sheet can show it whenever someone looks.

#pragma once

#include "ui_panel/settings_sheet.h"

// Reads both, once, at start-up: a flash read of about a kilobyte. Also prints
// them to serial.
void crash_report_read(SheetCrash* out);

// Before a restart the panel makes itself for want of memory: the next start
// then reads as LowMemory rather than as a plain restart.
void crash_report_mark_low_memory();

// The memory record of this run, kept where the next start can read it.
void crash_report_keep_memory(const char* text);
// What is on the screen and how the radar is set, kept the same way.
void crash_report_keep_view(const char* text);
