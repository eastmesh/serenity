#pragma once

#include <stdint.h>

namespace tdeck {

// Poll every loop, even without input. An expired deadline must stay expired
// across both the signed half-range at 24.9 days and the millis() rollover.
class InputDelay {
 public:
  void start(uint32_t now, uint32_t duration) {
    _start = now;
    _duration = duration;
  }

  bool active(uint32_t now) {
    if (now - _start >= _duration) _duration = 0;
    return _duration != 0;
  }

 private:
  uint32_t _start = 0;
  uint32_t _duration = 0;
};

}  // namespace tdeck
