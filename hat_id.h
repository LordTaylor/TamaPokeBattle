#pragma once
#include <stdint.h>

// Persistent IDs. The old NVS boolean and slot flag already encode 0 and 1.
enum HatId : uint8_t {
  HAT_NONE = 0, HAT_WOVEN = 1, HAT_SLIPPER, HAT_MOUSE, HAT_CROWN, HAT_FROG, HAT_WIZARD, HAT_COUNT
};
inline uint8_t validHat(uint8_t id) { return id < HAT_COUNT ? id : (uint8_t)HAT_NONE; }
