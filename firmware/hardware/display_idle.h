#pragma once
#include <Arduino.h>

// Read the clock after the touch handler has recorded lastInteraction.
// The loop's earlier timestamp can precede a touch by a few milliseconds.
inline uint8_t displayDimStage(uint32_t lastInteraction) {
  const uint32_t idle = uint32_t(millis()) - lastInteraction;
  return idle > 300000UL ? 2 : idle > 90000UL ? 1 : 0;
}
