#pragma once
#include "chess_search.h"

namespace chess {
enum class Phase : uint8_t { PlayerTurn, Promotion, Thinking, Finished };
enum class Ending : uint8_t { None, Checkmate, Stalemate, Repetition, FiftyMoves, Material, Resigned };
enum class Outcome : uint8_t { None, Win, Draw, Loss };  // for the player

// One game against the engine or a second player, without drawing, tasks or radio.
// Phase::Thinking is the turn of the other side, whoever that is.
class Match {
public:
  static constexpr int RESIGN_PLIES = 20;  // leaving a second player later than this loses, earlier it calls the game off

  void start(Level level, uint32_t seed);  // against the engine, the player has White
  void startVersus(Color player);
  bool restore(const char *fen, Level level, uint32_t seed);  // start from a given position

  const Position &position() const { return pos; }
  Phase phase() const { return state; }
  Ending ending() const { return end; }
  Outcome outcome() const { return result; }
  Level level() const { return strength; }
  Color player() const { return mine; }
  bool versus() const { return human; }
  uint16_t plies() const { return moves; }  // made by both sides
  Move lastMove() const { return last; }
  bool check() const { return pos.inCheck(); }

  // Player input. Each call returns false and changes nothing when it does not apply.
  bool select(Square s);  // own piece with at least one legal move
  void deselect();
  Square selected() const { return picked; }
  bool canReach(Square to) const;  // legal target of the selected piece
  bool play(Square to);            // may stop at Phase::Promotion
  Square promotionSquare() const { return pending; }
  bool promote(PieceType type);
  bool cancelPromotion();
  bool resign();

  // Engine. An answer counts only with the ticket of the latest request.
  uint32_t ticket() const { return number; }
  bool request(SearchRequest &out);
  bool answer(uint32_t ticket, const Move &m);

  // Second player. board is the low half of the position hash after the move, so both sides must agree on it.
  bool opponentMove(const Move &m, uint32_t board);
  bool opponentResigned();

private:
  Position pos;
  Phase state = Phase::Finished;
  Ending end = Ending::None;
  Outcome result = Outcome::None;
  Level strength = Normal;
  Color mine = White;
  bool human = false;
  uint16_t moves = 0;
  Square picked = NO_SQUARE, pending = NO_SQUARE;
  Move last;
  Move legal[MAX_MOVES];
  int legalCount = 0;
  uint64_t searchKeys[HISTORY_MAX], drawKeys[HISTORY_MAX];
  int played = 0;  // positions since the last capture or pawn move, the current one included
  uint32_t number = 0, random = 1;
  static uint32_t lastTicket;  // shared, so an answer can never fit a later game

  void begin(Level level, uint32_t seed);
  void resignFor(Outcome who);
  void remember();
  void commit(const Move &m);
  void nextTurn();
  void finish(Ending why, Outcome who);
  bool threefold() const;
  const Move *findLegal(const Move &m) const;
};
}
