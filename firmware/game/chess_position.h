#pragma once
#include <initializer_list>
#include <stdint.h>

// Chess rules without Arduino or drawing, so all of it runs in native tests.
namespace chess {
// 0x88 board: a1=0, h1=7, a8=112. A square is off the board when (sq & 0x88) is set.
using Square = uint8_t;
constexpr Square NO_SQUARE = 0xff;
constexpr Square square(int file, int rank) { return Square(rank * 16 + file); }
constexpr int fileOf(Square s) { return s & 7; }
constexpr int rankOf(Square s) { return s >> 4; }
constexpr int index64(Square s) { return rankOf(s) * 8 + fileOf(s); }  // for 64 entry tables
constexpr bool onBoard(int s) { return (s & 0x88) == 0; }

enum Color : uint8_t { White, Black };
constexpr Color other(Color c) { return Color(c ^ 1); }

enum PieceType : uint8_t { NoPiece, Pawn, Knight, Bishop, Rook, Queen, King };
using Piece = uint8_t;  // type in bits 0-2, colour in bit 3
constexpr Piece piece(Color c, PieceType t) { return Piece(t | (c << 3)); }
constexpr PieceType typeOf(Piece p) { return PieceType(p & 7); }
constexpr Color colorOf(Piece p) { return Color(p >> 3); }

enum CastlingRight : uint8_t { WhiteShort = 1, WhiteLong = 2, BlackShort = 4, BlackLong = 8 };

struct Move {
  Square from = NO_SQUARE, to = NO_SQUARE;
  PieceType promotion = NoPiece;
  bool valid() const { return from != NO_SQUARE; }
  bool operator==(const Move &m) const { return from == m.from && to == m.to && promotion == m.promotion; }
};

// What make() cannot derive again when taking a move back.
struct Undo {
  uint64_t hash;
  uint16_t quietPlies;
  Piece captured;
  uint8_t castling;
  Square enPassant;
};

class Position {
public:
  Position() { reset(); }
  void reset();
  bool fromFen(const char *fen);  // false leaves the start position

  Piece at(Square s) const { return board[s]; }
  Color side() const { return turn; }
  Square king(Color c) const { return kings[c]; }
  bool canCastle(CastlingRight r) const { return castling & r; }
  // Set only when an enemy pawn stands ready to capture.
  Square enPassant() const { return epSquare; }
  uint16_t quietPlies() const { return quiet; }  // since the last capture or pawn move
  uint64_t hash() const { return key; }
  uint64_t repetitionKey();  // ignores an en passant capture that would be illegal

  bool attacked(Square s, Color by) const;
  bool inCheck() const { return attacked(kings[turn], other(turn)); }
  bool isCapture(const Move &m) const;
  bool insufficientMaterial() const;

  // Takes any pseudo-legal move. The caller checks whether the king was left in check.
  void make(const Move &m, Undo &u);
  void unmake(const Move &m, const Undo &u);
  bool leavesKingSafe(const Move &m);
  void makeNull(Undo &u);
  void unmakeNull(const Undo &u);

private:
  Piece board[128];
  Square kings[2];
  Color turn;
  uint8_t castling;
  Square epSquare;
  uint16_t quiet;
  uint64_t key;

  void clear();
  void put(Square s, Piece p);
  void lift(Square s);
  void setCastling(uint8_t rights);
  void setEnPassant(Square s);
  bool pawnReady(Square target, Color by) const;
  void save(Undo &u, Piece captured) const;
};
}
