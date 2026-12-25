#pragma once
#include <stdint.h>

namespace chess {
constexpr int8_t KNIGHT_STEPS[8] = {33, 31, 18, 14, -14, -18, -31, -33};
// Rook directions first, then bishop directions.
constexpr int8_t ROYAL_STEPS[8] = {16, -16, 1, -1, 17, 15, -15, -17};
}
