#pragma once
#include "chess_position.h"

namespace chess {
constexpr int MAX_MOVES = 256;  // no reachable position has more than 218

// Moves that follow piece movement but may leave the king in check.
// `noisyOnly` keeps captures and promotions. Returns the number written to `out`.
int pseudoMoves(const Position &p, Move out[MAX_MOVES], bool noisyOnly = false);
int legalMoves(Position &p, Move out[MAX_MOVES]);
bool hasLegalMove(Position &p);
}
