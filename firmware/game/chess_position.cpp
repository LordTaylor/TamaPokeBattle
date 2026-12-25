#include "chess_position.h"
#include "chess_steps.h"
#include <string.h>

namespace chess {
namespace {
// Fixed random numbers that identify a position (Zobrist hashing), built at compile time.
struct Keys {
  uint64_t pieces[16][64] = {}, castling[16] = {}, epFile[8] = {}, black = 0;
  static constexpr uint64_t next(uint64_t &state) {
    uint64_t z = (state += 0x9e3779b97f4a7c15ULL);
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
    return z ^ (z >> 31);
  }
  constexpr Keys() {
    uint64_t state = 0x54616d61506f6b65ULL;
    for (auto &row : pieces) for (auto &k : row) k = next(state);
    for (auto &k : castling) k = next(state);
    for (auto &k : epFile) k = next(state);
    black = next(state);
  }
};
constexpr Keys KEYS;

constexpr int index64(Square s) { return rankOf(s) * 8 + fileOf(s); }

// Rights lost when a piece leaves or lands on this square.
uint8_t rightsAt(Square s) {
  switch (s) {
    case square(4, 0): return WhiteShort | WhiteLong;
    case square(7, 0): return WhiteShort;
    case square(0, 0): return WhiteLong;
    case square(4, 7): return BlackShort | BlackLong;
    case square(7, 7): return BlackShort;
    case square(0, 7): return BlackLong;
    default: return 0;
  }
}

struct RookHop { Square from, to; };
RookHop rookHop(const Move &m) {
  const int rank = rankOf(m.to);
  return m.to > m.from ? RookHop{square(7, rank), square(5, rank)} : RookHop{square(0, rank), square(3, rank)};
}

constexpr const char *START = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";
constexpr const char *LETTERS = " PNBRQK  pnbrqk";
}

void Position::clear() {
  memset(board, 0, sizeof board);
  kings[White] = kings[Black] = NO_SQUARE;
  turn = White;
  castling = 0;
  epSquare = NO_SQUARE;
  quiet = 0;
  key = KEYS.castling[0];
}

void Position::reset() { fromFen(START); }

bool Position::fromFen(const char *fen) {
  clear();
  const auto fail = [this] { reset(); return false; };
  int file = 0, rank = 7;
  for (; *fen && *fen != ' '; ++fen) {
    if (*fen == '/') {
      if (file != 8 || --rank < 0) return fail();
      file = 0;
    } else if (*fen >= '1' && *fen <= '8') {
      file += *fen - '0';
      if (file > 8) return fail();
    } else {
      const char *letter = strchr(LETTERS, *fen);
      if (!letter || file > 7) return fail();
      const Piece p = Piece(letter - LETTERS);
      if (typeOf(p) == King && kings[colorOf(p)] != NO_SQUARE) return fail();
      if (typeOf(p) == Pawn && (rank == 0 || rank == 7)) return fail();
      put(square(file++, rank), p);
    }
  }
  if (rank || file != 8 || kings[White] == NO_SQUARE || kings[Black] == NO_SQUARE) return fail();
  if (*fen++ != ' ' || (*fen != 'w' && *fen != 'b')) return fail();
  if (*fen++ == 'b') { turn = Black; key ^= KEYS.black; }
  if (*fen++ != ' ') return fail();

  uint8_t rights = 0;
  for (; *fen && *fen != ' '; ++fen) {
    if (*fen == 'K') rights |= WhiteShort;
    else if (*fen == 'Q') rights |= WhiteLong;
    else if (*fen == 'k') rights |= BlackShort;
    else if (*fen == 'q') rights |= BlackLong;
    else if (*fen != '-') return fail();
  }
  // Keep only rights whose king and rook are still at home.
  for (Color c : {White, Black}) {
    const int home = c == White ? 0 : 7;
    const uint8_t both = rightsAt(square(4, home));
    if (at(square(4, home)) != piece(c, King)) rights &= ~both;
    if (at(square(7, home)) != piece(c, Rook)) rights &= ~rightsAt(square(7, home));
    if (at(square(0, home)) != piece(c, Rook)) rights &= ~rightsAt(square(0, home));
  }
  setCastling(rights);

  if (*fen++ != ' ') return fail();
  if (*fen >= 'a' && *fen <= 'h') {
    const int epFile = *fen++ - 'a';
    if (*fen != (turn == White ? '6' : '3')) return fail();
    const Square target = square(epFile, turn == White ? 5 : 2);
    const Square pawn = square(epFile, turn == White ? 4 : 3);
    if (at(target) == NoPiece && at(pawn) == piece(other(turn), Pawn) && pawnReady(target, turn)) setEnPassant(target);
  } else if (*fen != '-') return fail();
  if (*++fen == ' ') {
    ++fen;
    for (; *fen >= '0' && *fen <= '9' && quiet < 1000; ++fen) quiet = quiet * 10 + (*fen - '0');
  }
  if (attacked(kings[other(turn)], turn)) return fail();  // the side that just moved is in check
  return true;
}

void Position::put(Square s, Piece p) {
  board[s] = p;
  key ^= KEYS.pieces[p][index64(s)];
  if (typeOf(p) == King) kings[colorOf(p)] = s;
}

void Position::lift(Square s) {
  key ^= KEYS.pieces[board[s]][index64(s)];
  board[s] = NoPiece;
}

void Position::setCastling(uint8_t rights) {
  key ^= KEYS.castling[castling] ^ KEYS.castling[rights];
  castling = rights;
}

void Position::setEnPassant(Square s) {
  if (epSquare != NO_SQUARE) key ^= KEYS.epFile[fileOf(epSquare)];
  epSquare = s;
  if (s != NO_SQUARE) key ^= KEYS.epFile[fileOf(s)];
}

bool Position::pawnReady(Square target, Color by) const {
  const int behind = by == White ? -16 : 16;
  for (int side : {-1, 1}) {
    const int from = target + behind + side;
    if (onBoard(from) && board[from] == piece(by, Pawn)) return true;
  }
  return false;
}

uint64_t Position::repetitionKey() {
  if (epSquare == NO_SQUARE) return key;
  const int behind = turn == White ? -16 : 16;
  for (int side : {-1, 1}) {
    const int from = epSquare + behind + side;
    if (onBoard(from) && board[from] == piece(turn, Pawn) && leavesKingSafe({Square(from), epSquare, NoPiece})) return key;
  }
  return key ^ KEYS.epFile[fileOf(epSquare)];
}

bool Position::attacked(Square s, Color by) const {
  const int behind = by == White ? -16 : 16;
  for (int side : {-1, 1}) {
    const int from = s + behind + side;
    if (onBoard(from) && board[from] == piece(by, Pawn)) return true;
  }
  for (int step : KNIGHT_STEPS) {
    const int from = s + step;
    if (onBoard(from) && board[from] == piece(by, Knight)) return true;
  }
  for (int i = 0; i < 8; ++i) {
    const int step = ROYAL_STEPS[i];
    const PieceType slider = i < 4 ? Rook : Bishop;
    int from = s + step;
    if (onBoard(from) && board[from] == piece(by, King)) return true;
    while (onBoard(from) && !board[from]) from += step;
    if (!onBoard(from) || colorOf(board[from]) != by) continue;
    const PieceType t = typeOf(board[from]);
    if (t == slider || t == Queen) return true;
  }
  return false;
}

bool Position::isCapture(const Move &m) const {
  return board[m.to] || (m.to == epSquare && typeOf(board[m.from]) == Pawn);
}

bool Position::insufficientMaterial() const {
  int knights = 0, bishops[2] = {0, 0};
  for (int s = 0; s < 128; ++s) {
    if (!onBoard(s)) { s += 7; continue; }
    switch (typeOf(board[s])) {
      case NoPiece: case King: break;
      case Knight: ++knights; break;
      case Bishop: ++bishops[(fileOf(s) + rankOf(s)) & 1]; break;
      default: return false;
    }
  }
  // Bishops that all stand on one colour can never give mate, whatever their number.
  if (!knights) return !bishops[0] || !bishops[1];
  return knights == 1 && !bishops[0] && !bishops[1];
}

void Position::save(Undo &u, Piece captured) const { u = {key, quiet, captured, castling, epSquare}; }

void Position::make(const Move &m, Undo &u) {
  const Piece moved = board[m.from];
  const Color us = turn;
  const int forward = us == White ? 16 : -16;
  const bool pawn = typeOf(moved) == Pawn;
  const bool passing = pawn && m.to == epSquare;
  const Square victim = passing ? Square(m.to - forward) : m.to;
  save(u, board[victim]);

  if (board[victim]) lift(victim);
  lift(m.from);
  put(m.to, m.promotion ? piece(us, m.promotion) : moved);
  if (typeOf(moved) == King && (m.to == m.from + 2 || m.to + 2 == m.from)) {
    const RookHop hop = rookHop(m);
    lift(hop.from);
    put(hop.to, piece(us, Rook));
  }

  if (castling) setCastling(castling & ~(rightsAt(m.from) | rightsAt(m.to)));
  const Square skipped = Square(m.from + forward);
  setEnPassant(pawn && m.to == m.from + 2 * forward && pawnReady(skipped, other(us)) ? skipped : NO_SQUARE);
  quiet = pawn || u.captured ? 0 : quiet + 1;
  turn = other(us);
  key ^= KEYS.black;
}

void Position::unmake(const Move &m, const Undo &u) {
  turn = other(turn);
  const int forward = turn == White ? 16 : -16;
  const Piece moved = m.promotion ? piece(turn, Pawn) : board[m.to];
  board[m.to] = NoPiece;
  board[m.from] = moved;
  if (typeOf(moved) == King) {
    kings[turn] = m.from;
    if (m.to == m.from + 2 || m.to + 2 == m.from) {
      const RookHop hop = rookHop(m);
      board[hop.to] = NoPiece;
      board[hop.from] = piece(turn, Rook);
    }
  }
  const bool passing = typeOf(moved) == Pawn && m.to == u.enPassant;
  board[passing ? m.to - forward : m.to] = u.captured;
  castling = u.castling;
  epSquare = u.enPassant;
  quiet = u.quietPlies;
  key = u.hash;
}

bool Position::leavesKingSafe(const Move &m) {
  Undo u;
  make(m, u);
  const bool safe = !attacked(kings[other(turn)], turn);
  unmake(m, u);
  return safe;
}

void Position::makeNull(Undo &u) {
  save(u, NoPiece);
  setEnPassant(NO_SQUARE);
  quiet = 0;  // positions before a skipped move do not count as repetitions
  turn = other(turn);
  key ^= KEYS.black;
}

void Position::unmakeNull(const Undo &u) {
  turn = other(turn);
  epSquare = u.enPassant;
  quiet = u.quietPlies;
  key = u.hash;
}
}
