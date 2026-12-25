#pragma once
#include <stdint.h>

// Movement for creatures whose artwork has no walking or sleeping clip.
namespace pet_motion {
constexpr uint32_t HOP_MS = 400, BREATH_MS = 3200;

// Height above the ground: one small hop after another.
constexpr int hop(uint32_t t, int height) {
  const int p = (int)(t % HOP_MS), n = (int)HOP_MS;
  return 4 * height * p / n * (n - p) / n;
}
// How much smaller a sleeper is drawn: slow breathing on a still frame.
constexpr int breath(uint32_t t) {
  const int p = (int)(t % BREATH_MS), half = (int)BREATH_MS / 2;
  return 4 * (p < half ? p : 2 * half - p) / half;
}
}  // namespace pet_motion
