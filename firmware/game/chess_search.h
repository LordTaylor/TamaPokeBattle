#pragma once
#include <atomic>
#include "chess_moves.h"

namespace chess {
enum Level : uint8_t { Easy, Normal, Hard, VeryEasy };  // VeryEasy came last, the numbers stay

constexpr int HISTORY_MAX = 101;  // the 50 move rule ends the game before more can pile up

// Everything the engine needs, copied so the game can go on while it thinks.
struct SearchRequest {
  Position position;
  uint64_t history[HISTORY_MAX];  // earlier positions since the last capture or pawn move, oldest first
  uint8_t historyCount = 0;
  Level level = Normal;
  uint32_t seed = 1;
  uint32_t ticket = 1;  // identifies this request, later requests have higher numbers
};

// The board supplies the clock and gives other tasks a turn; native tests can leave both out.
struct SearchHooks {
  uint32_t (*millis)() = nullptr;
  void (*pause)() = nullptr;
  uint32_t nodeLimit = 0;  // repeatable strength in tests, 0 = none
};

struct SearchResult {
  Move move;             // invalid when cancelled or when no legal move exists
  uint32_t ticket = 0;   // of the request it answers
  int score = 0;         // centipawns for the side to move
  uint8_t depth = 0;     // last depth searched completely
  uint32_t nodes = 0;
};

constexpr int MATE = 30000;
constexpr int MATE_BOUND = MATE - 1000;

// About 20 KB. Allocate it for the duration of a game instead of placing it on a task stack.
// The deepest line needs about 7 KB of stack on the board, so give its task 12 KB.
class Search {
public:
  SearchResult run(const SearchRequest &request, const SearchHooks &hooks);
  // From any task: drops this request and all earlier ones, whether running or still waiting.
  // run() then returns an invalid move. Later requests are not affected.
  // Call it with rising numbers only: an older one would revive what was dropped since.
  void cancel(uint32_t ticket) { cancelled = ticket; }

private:
  static constexpr int MAX_PLY = 40;
  static constexpr int ARENA = 2048;
  enum AfterMove : uint8_t { GoesOn, Mated, Stuck };
  struct RootMove { Move move; uint8_t jitter; AfterMove after; int score; };

  Position position;
  SearchHooks hooks;
  std::atomic<uint32_t> cancelled{0};
  uint32_t ticket;
  bool expired;
  uint32_t nodes, startedAt, timeLimit;
  Move arena[ARENA];       // move lists of all open plies, one after another
  int32_t order[ARENA];
  int arenaUsed;
  RootMove root[MAX_MOVES];
  Move killers[MAX_PLY][2];
  uint16_t quietScore[16][64];
  uint64_t keys[HISTORY_MAX + MAX_PLY + 1];
  int keyCount;
  uint32_t random;

  uint32_t roll(uint32_t n);
  bool dropped() const { return int32_t(ticket - cancelled.load(std::memory_order_relaxed)) <= 0; }
  bool outOfTime();
  bool repeated() const;
  void rank(int first, int count, int ply);
  AfterMove afterMove(const Move &m);
  void pickBest(int from, int end);
  bool hopeless(const Move &m, int standing, int alpha) const;
  int negamax(int depth, int alpha, int beta, int ply, bool afterNull);
  int quiesce(int alpha, int beta, int ply);
  int child(const Move &m, int depth, int alpha, int beta, int ply);
};
}
