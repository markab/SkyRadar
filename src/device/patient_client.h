// A network client that waits politely when nothing has arrived.
//
// HTTPClient reads a body of known length in a loop that never sleeps and
// never times out: while the server is silent it asks the socket again and
// again, yielding only to tasks of its own priority. A reply that stalled
// half way therefore kept core 0's idle task from running, and after five
// seconds the task watchdog restarted the panel (seen in the field, in
// sky_poll). Here an empty read sleeps for a moment instead, and a connection
// silent for longer than `quiet_ms` is closed, which ends HTTPClient's loop.

#pragma once

#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

template <class Base>
class Patient : public Base {
 public:
  uint32_t quiet_ms = 12000;

  int read(uint8_t* buf, size_t size) override {
    const int got = Base::read(buf, size);
    if (size == 0) return got;   // connected() asking, not a read
    if (got > 0) {
      waiting_since_ = 0;
      return got;
    }
    const uint32_t now = millis();
    if (waiting_since_ == 0) {
      waiting_since_ = now | 1u;
    } else if (now - waiting_since_ > quiet_ms) {
      waiting_since_ = 0;
      Base::stop();
      return -1;
    }
    vTaskDelay(pdMS_TO_TICKS(2));
    return got;
  }
  int read() override { return Base::read(); }

 private:
  uint32_t waiting_since_ = 0;
};
