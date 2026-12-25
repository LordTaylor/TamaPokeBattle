#pragma once
#include "chess_position.h"

namespace chess {
constexpr int PIECE_VALUE[7] = {0, 100, 320, 330, 500, 900, 0};
// Centipawns, positive when the side to move stands better.
int evaluate(const Position &p);
}
