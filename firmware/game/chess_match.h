#pragma once
#include "chess_search.h"

namespace chess {
enum class Phase : uint8_t { PlayerTurn, Promotion, Thinking, Finished };
enum class Ending : uint8_t { None, Checkmate, Stalemate, Repetition, FiftyMoves, Material, Resigned };
enum class Outcome : uint8_t { None, Win, Draw, Loss };  // for the player

// One game against the engine, without drawing or tasks. The player has White.
class Match {
public:
  static constexpr Color PLAYER = White;

  void start(Level level, uint32_t seed);
  bool restore(const char *fen, Level level, uint32_t seed);  // start from a given position

  const Position &position() const { return pos; }
  Phase phase() const { return state; }
  Ending ending() const { return end; }
  Outcome outcome() const { return result; }
  Level level() const { return strength; }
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

  // Engine. An answer counts only with the ticket of the request it belongs to.
  uint32_t ticket() const { return number; }
  bool request(SearchRequest &out);
  bool answer(uint32_t ticket, const Move &m);

private:
  Position pos;
  Phase state = Phase::Finished;
  Ending end = Ending::None;
  Outcome result = Outcome::None;
  Level strength = Normal;
  Square picked = NO_SQUARE, pending = NO_SQUARE;
  Move last;
  Move legal[MAX_MOVES];
  int legalCount = 0;
  uint64_t searchKeys[HISTORY_MAX], drawKeys[HISTORY_MAX];
  int played = 0;  // positions since the last capture or pawn move, the current one included
  uint32_t number = 0, random = 1;
  static uint32_t lastTicket;  // shared, so an answer can never fit a later game

  void begin(Level level, uint32_t seed);
  void remember();
  void commit(const Move &m);
  void nextTurn();
  void finish(Ending why, Outcome who);
  bool threefold() const;
  const Move *findLegal(const Move &m) const;
};
}
