#pragma once
#include "chess_search.h"

// Runs the chess engine in its own task on core 0, so the loop keeps drawing and reading touch.
// One worker lives as long as the game on screen. Call it only from the loop.
class ChessWorker {
public:
  ~ChessWorker() { end(); }
  bool begin();  // false when there is not enough memory
  void end();    // returns at once; the task drops its search and frees its memory itself

  bool idle() const;
  void submit(const chess::SearchRequest &request);
  bool poll(chess::SearchResult &result);

  uint32_t lastMillis() const;
  uint32_t freeStack() const;  // smallest reserve seen so far, in bytes

private:
  struct Shared;
  Shared *shared = nullptr;
  uint32_t ticket = 0;
  bool beginIn(uint32_t memory);
  static void destroy(Shared *s);
  static void task(void *arg);
};
