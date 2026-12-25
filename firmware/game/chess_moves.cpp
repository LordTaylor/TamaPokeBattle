#include "chess_moves.h"
#include "chess_steps.h"

namespace chess {
namespace {
struct Writer {
  Move *out;
  int count = 0;
  void add(int from, int to, PieceType promotion = NoPiece) { out[count++] = {Square(from), Square(to), promotion}; }
};

void pawnMoves(const Position &p, Square from, bool noisyOnly, Writer &w) {
  const Color us = p.side();
  const int forward = us == White ? 16 : -16;
  const bool promotes = rankOf(from) == (us == White ? 6 : 1);
  const auto add = [&](int to) {
    if (!promotes) { w.add(from, to); return; }
    for (PieceType t : {Queen, Knight, Rook, Bishop}) w.add(from, to, t);
  };
  for (int side : {-1, 1}) {
    const int to = from + forward + side;
    if (!onBoard(to)) continue;
    const Piece target = p.at(Square(to));
    if (target ? colorOf(target) != us : to == p.enPassant()) add(to);
  }
  const int one = from + forward;
  if (p.at(Square(one)) || (noisyOnly && !promotes)) return;
  add(one);
  const int two = one + forward;
  if (!noisyOnly && rankOf(from) == (us == White ? 1 : 6) && !p.at(Square(two))) w.add(from, two);
}

void castlingMoves(const Position &p, Writer &w) {
  const Color us = p.side(), them = other(us);
  const Square home = square(4, us == White ? 0 : 7);
  const bool shortSide = p.canCastle(us == White ? WhiteShort : BlackShort);
  const bool longSide = p.canCastle(us == White ? WhiteLong : BlackLong);
  if ((!shortSide && !longSide) || p.attacked(home, them)) return;
  const auto empty = [&](int step) { return !p.at(Square(home + step)); };
  // The square the king lands on is covered by the usual king safety test.
  if (shortSide && empty(1) && empty(2) && !p.attacked(Square(home + 1), them)) w.add(home, home + 2);
  if (longSide && empty(-1) && empty(-2) && empty(-3) && !p.attacked(Square(home - 1), them)) w.add(home, home - 2);
}
}

int pseudoMoves(const Position &p, Move out[MAX_MOVES], bool noisyOnly) {
  Writer w{out};
  const Color us = p.side();
  for (int s = 0; s < 128; ++s) {
    if (!onBoard(s)) { s += 7; continue; }
    const Piece mover = p.at(Square(s));
    if (!mover || colorOf(mover) != us) continue;
    const PieceType type = typeOf(mover);
    if (type == Pawn) { pawnMoves(p, Square(s), noisyOnly, w); continue; }
    const bool slides = type == Bishop || type == Rook || type == Queen;
    const int8_t *steps = type == Knight ? KNIGHT_STEPS : ROYAL_STEPS;
    for (int i = type == Bishop ? 4 : 0; i < (type == Rook ? 4 : 8); ++i) {
      for (int to = s + steps[i]; onBoard(to); to += steps[i]) {
        const Piece target = p.at(Square(to));
        if (target ? colorOf(target) != us : !noisyOnly) w.add(s, to);
        if (target || !slides) break;
      }
    }
  }
  if (!noisyOnly) castlingMoves(p, w);
  return w.count;
}

int legalMoves(Position &p, Move out[MAX_MOVES]) {
  const int n = pseudoMoves(p, out);
  int kept = 0;
  for (int i = 0; i < n; ++i) if (p.leavesKingSafe(out[i])) out[kept++] = out[i];
  return kept;
}

bool hasLegalMove(Position &p) {
  Move moves[MAX_MOVES];
  const int n = pseudoMoves(p, moves);
  for (int i = 0; i < n; ++i) if (p.leavesKingSafe(moves[i])) return true;
  return false;
}
}
