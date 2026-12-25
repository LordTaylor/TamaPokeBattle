#include "chess_eval.h"

namespace chess {
namespace {
// Square bonuses of the well-known "simplified evaluation function", seen from White with a8 first.
constexpr int8_t SQUARES[8][64] = {
  {},
  {  0,  0,  0,  0,  0,  0,  0,  0, 50, 50, 50, 50, 50, 50, 50, 50,
    10, 10, 20, 30, 30, 20, 10, 10,  5,  5, 10, 25, 25, 10,  5,  5,
     0,  0,  0, 20, 20,  0,  0,  0,  5, -5,-10,  0,  0,-10, -5,  5,
     5, 10, 10,-20,-20, 10, 10,  5,  0,  0,  0,  0,  0,  0,  0,  0},
  {-50,-40,-30,-30,-30,-30,-40,-50,-40,-20,  0,  0,  0,  0,-20,-40,
   -30,  0, 10, 15, 15, 10,  0,-30,-30,  5, 15, 20, 20, 15,  5,-30,
   -30,  0, 15, 20, 20, 15,  0,-30,-30,  5, 10, 15, 15, 10,  5,-30,
   -40,-20,  0,  5,  5,  0,-20,-40,-50,-40,-30,-30,-30,-30,-40,-50},
  {-20,-10,-10,-10,-10,-10,-10,-20,-10,  0,  0,  0,  0,  0,  0,-10,
   -10,  0,  5, 10, 10,  5,  0,-10,-10,  5,  5, 10, 10,  5,  5,-10,
   -10,  0, 10, 10, 10, 10,  0,-10,-10, 10, 10, 10, 10, 10, 10,-10,
   -10,  5,  0,  0,  0,  0,  5,-10,-20,-10,-10,-10,-10,-10,-10,-20},
  {  0,  0,  0,  0,  0,  0,  0,  0,  5, 10, 10, 10, 10, 10, 10,  5,
    -5,  0,  0,  0,  0,  0,  0, -5, -5,  0,  0,  0,  0,  0,  0, -5,
    -5,  0,  0,  0,  0,  0,  0, -5, -5,  0,  0,  0,  0,  0,  0, -5,
    -5,  0,  0,  0,  0,  0,  0, -5,  0,  0,  0,  5,  5,  0,  0,  0},
  {-20,-10,-10, -5, -5,-10,-10,-20,-10,  0,  0,  0,  0,  0,  0,-10,
   -10,  0,  5,  5,  5,  5,  0,-10, -5,  0,  5,  5,  5,  5,  0, -5,
     0,  0,  5,  5,  5,  5,  0, -5,-10,  5,  5,  5,  5,  5,  0,-10,
   -10,  0,  5,  0,  0,  0,  0,-10,-20,-10,-10, -5, -5,-10,-10,-20},
  {-30,-40,-40,-50,-50,-40,-40,-30,-30,-40,-40,-50,-50,-40,-40,-30,
   -30,-40,-40,-50,-50,-40,-40,-30,-30,-40,-40,-50,-50,-40,-40,-30,
   -20,-30,-30,-40,-40,-30,-30,-20,-10,-20,-20,-20,-20,-20,-20,-10,
    20, 20,  0,  0,  0,  0, 20, 20, 20, 30, 10,  0,  0, 10, 30, 20},
  // the king once few pieces are left
  {-50,-40,-30,-20,-20,-30,-40,-50,-30,-20,-10,  0,  0,-10,-20,-30,
   -30,-10, 20, 30, 30, 20,-10,-30,-30,-10, 30, 40, 40, 30,-10,-30,
   -30,-10, 30, 40, 40, 30,-10,-30,-30,-10, 20, 30, 30, 20,-10,-30,
   -30,-30,  0,  0,  0,  0,-30,-30,-50,-30,-30,-30,-30,-30,-30,-50}
};
constexpr int KING_ENDGAME = 7;
constexpr int ENDGAME_PIECES = 1300;  // officers per side, at most a queen and a minor or two rooks
constexpr int BISHOP_PAIR = 30;
constexpr int PASSED[8] = {0, 5, 10, 20, 35, 60, 100, 0};  // by ranks advanced

int bonus(int table, Color c, Square s) {
  const int rank = c == White ? 7 - rankOf(s) : rankOf(s);
  return SQUARES[table][rank * 8 + fileOf(s)];
}
int absolute(int v) { return v < 0 ? -v : v; }
int larger(int a, int b) { return a > b ? a : b; }

// One side's pawns, with the least advanced one on every file.
struct Pawns {
  uint8_t squares[8], count = 0;
  int8_t rearmost[8] = {8, 8, 8, 8, 8, 8, 8, 8};  // in ranks from the owner's side
};

int passedPawns(const Pawns &own, const Pawns &enemy, Color c) {
  int total = 0;
  for (int i = 0; i < own.count; ++i) {
    const Square s = own.squares[i];
    const int advanced = c == White ? rankOf(s) : 7 - rankOf(s);
    bool passed = true;
    for (int f = fileOf(s) - 1; f <= fileOf(s) + 1; ++f) {
      // An enemy pawn at home stands on our seventh rank, so its rank counts from the other side.
      if (f >= 0 && f < 8 && enemy.rearmost[f] < 8 && 7 - enemy.rearmost[f] > advanced) passed = false;
    }
    if (passed) total += PASSED[advanced];
  }
  return total;
}

// Without this a won endgame drifts: push the bare king to the edge and bring ours closer.
int cornering(Square winner, Square loser) {
  const int fromCentre = absolute(2 * fileOf(loser) - 7) + absolute(2 * rankOf(loser) - 7);
  const int apart = larger(absolute(fileOf(winner) - fileOf(loser)), absolute(rankOf(winner) - rankOf(loser)));
  return fromCentre * 8 + (7 - apart) * 12;
}
}

int evaluate(const Position &p) {
  int score[2] = {0, 0}, officers[2] = {0, 0}, bishops[2] = {0, 0};
  Pawns pawns[2];
  for (int i = 0; i < 128; ++i) {
    if (!onBoard(i)) { i += 7; continue; }
    const Square s = Square(i);
    const Piece at = p.at(s);
    if (!at) continue;
    const PieceType type = typeOf(at);
    const Color c = colorOf(at);
    if (type == King) continue;
    score[c] += PIECE_VALUE[type] + bonus(type, c, s);
    if (type == Pawn) {
      Pawns &own = pawns[c];
      if (own.count < 8) own.squares[own.count++] = s;
      const int8_t rank = c == White ? rankOf(s) : 7 - rankOf(s);
      if (rank < own.rearmost[fileOf(s)]) own.rearmost[fileOf(s)] = rank;
    } else {
      officers[c] += PIECE_VALUE[type];
      if (type == Bishop) ++bishops[c];
    }
  }
  const bool endgame = officers[White] <= ENDGAME_PIECES && officers[Black] <= ENDGAME_PIECES;
  for (Color c : {White, Black}) {
    const Color them = other(c);
    score[c] += bonus(endgame ? KING_ENDGAME : King, c, p.king(c));
    if (bishops[c] >= 2) score[c] += BISHOP_PAIR;
    score[c] += passedPawns(pawns[c], pawns[them], c);
    if (!officers[them] && !pawns[them].count && officers[c] >= PIECE_VALUE[Rook])
      score[c] += cornering(p.king(c), p.king(them));
  }
  const int white = score[White] - score[Black];
  return p.side() == White ? white : -white;
}
}
