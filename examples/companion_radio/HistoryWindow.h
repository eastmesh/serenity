#pragma once

#include <stdint.h>

namespace history {

// Flash can be smaller than the RAM ring. Once a sequence has fallen out of
// the flash window its slot belongs to a newer message, even after a late ACK.
inline bool inFlashWindow(uint32_t seq, uint32_t latest, uint32_t slots) {
  return latest - seq < slots;
}

// Only run again if at least one message is still waiting for an ACK.
template <typename Message, typename Changed>
bool expirePending(Message* ring, int head, int count, int capacity, uint32_t now, Changed changed) {
  bool waiting = false;
  for (int i = 0; i < count; i++) {
    Message& m = ring[(head + i) % capacity];
    if (m.status != Message::PENDING) continue;
    if (static_cast<int32_t>(now - m.deadline_ms) < 0) {
      waiting = true;
    } else {
      m.status = Message::UNCONFIRMED;
      changed(&m);
    }
  }
  return waiting;
}

}  // namespace history
