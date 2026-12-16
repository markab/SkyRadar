// Fixed receive buffers for the link to the WiFi chip.
//
// The ESP32-P4 has no radio: WiFi is an ESP32-C6 reached over SDIO by
// Espressif's esp-hosted driver. For each burst from the chip the driver wants
// one aligned block of internal RAM as large as the burst, grows it by freeing
// and asking again, and aborts the panel if it cannot have it. After hours of
// use internal RAM is in pieces, and a 30 KB block is not always there: that
// was the crash at wide ranges (sdio_drv.c, in sdio_read_task).
//
// So the two blocks the driver ends up holding are set aside at start, before
// anything has broken the heap up, and handed to it whenever it asks.

#pragma once

#include <stdint.h>

// Call once, before WiFi starts.
void hosted_buffers_begin();

// Sixteen single packets are set aside as well. The driver's packet pool grows
// from the heap a packet at a time and aborts the panel if the heap has none
// at that instant (sdio_drv.c, in sdio_data_to_rx_buf_task); the spares are
// handed over only then.

// The largest block the driver has asked for, in bytes, how many requests were
// too large for the fixed buffers, and how many spare packets have been called
// on. For the log.
uint32_t hosted_buffers_largest();
uint32_t hosted_buffers_overflows();
uint32_t hosted_buffers_spare_used();
