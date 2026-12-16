#pragma once

// Called from setup and the main loop only. Use fixed stage names, never user data.
namespace TDeckBoot {
void begin();
void mark(const char* stage);
void poll();
}  // namespace TDeckBoot
