#pragma once
#include "chess_match.h"
#include "training_ui.h"

namespace chessui {
using pocket::Rect;
constexpr int CELL = 40, SNAP = 30, DRAG = 14;
constexpr Rect board{73, 73, 8 * CELL, 8 * CELL};
constexpr Rect lowButton{163, 402, 140, 42};
constexpr Rect leaveYes{83, 244, 142, 54}, leaveNo{241, 244, 142, 54};
constexpr chess::PieceType PROMOTIONS[] = {chess::Queen, chess::Rook, chess::Bishop, chess::Knight};
constexpr Rect promotion(int i) { return {77 + 80 * i, 193, 72, 80}; }

constexpr Rect cell(chess::Square s) {
  return {board.x + chess::fileOf(s) * CELL, board.y + (7 - chess::rankOf(s)) * CELL, CELL, CELL};
}
inline chess::Square squareAt(int x, int y) {
  if (!board.hit(x, y)) return chess::NO_SQUARE;
  return chess::square((x - board.x) / CELL, 7 - (y - board.y) / CELL);
}

// Touch and turns of one game, without drawing or the engine task.
class Game {
public:
  enum Event : uint8_t { Nothing, Tapped, Picked, Moved, Replied, Finished, Again, Leave };
  static constexpr uint32_t REPLY_MS = 600;  // an instant answer would be easy to miss

  chess::Match match;
  bool dirty = true;

  void start(chess::Level level, uint32_t seed) {
    match.start(level, seed);
    fresh();
  }
  bool restore(const char *fen, chess::Level level, uint32_t seed) {
    if (!match.restore(fen, level, seed)) return false;
    fresh();
    return true;
  }

  bool thinking() const { return match.phase() == chess::Phase::Thinking; }
  bool leaving() const { return asksToLeave; }
  bool summary() const { return showsResult; }
  const chess::SearchResult &lastReply() const { return reply; }
  chess::Square hover() const { return aimed; }

  Event press(int x, int y) {
    held = buttonAt(x, y);
    onBoard = grabbed = false;
    if (held != None || asksToLeave || match.phase() != chess::Phase::PlayerTurn) return Nothing;
    onBoard = true;
    const chess::Square own = squareAt(x, y);
    if (!match.canReach(own) && own != match.selected() && match.select(own)) {
      grabbed = true;
      pressX = x;
      pressY = y;
      setAim(own);
      dirty = true;
      return Picked;
    }
    setAim(aim(x, y));
    return Nothing;
  }
  void drag(int x, int y) {
    if (!onBoard || resting(x, y)) return;
    grabbed = false;  // a real drag from here on, even when it comes back
    setAim(aim(x, y));
  }
  Event release(int x, int y) {
    const uint8_t pressed = held;
    held = None;
    if (pressed != None) return pressed == buttonAt(x, y) ? click(pressed) : Nothing;
    if (!onBoard) return Nothing;
    drag(x, y);
    const chess::Square target = aim(x, y);
    const bool pickedUp = grabbed;
    cancelTouch();
    dirty = true;
    if (pickedUp) return Nothing;
    if (match.play(target)) return match.phase() == chess::Phase::Finished ? finished() : Moved;
    if (target != match.selected() && match.select(target)) return Picked;
    match.deselect();
    return Nothing;
  }
  void cancelTouch() {
    held = None;
    onBoard = grabbed = false;
    setAim(chess::NO_SQUARE);
  }

  // Engine: bool idle(), void submit(const SearchRequest &), bool poll(SearchResult &).
  template <class Engine> Event tick(uint32_t now, Engine &engine) {
    if (!thinking()) return Nothing;
    if (!waiting) {
      if (!engine.idle()) return Nothing;
      chess::SearchRequest request;
      if (!match.request(request)) return Nothing;
      engine.submit(request);
      askedAt = now;
      waiting = true;
      replied = false;
      return Nothing;
    }
    if (!replied) replied = engine.poll(reply);
    if (!replied || now - askedAt < REPLY_MS) return Nothing;
    waiting = replied = false;
    if (!match.answer(reply.ticket, reply.move)) return Nothing;  // asks again on the next tick
    dirty = true;
    return match.phase() == chess::Phase::Finished ? finished() : Replied;
  }

  // The square a finger at x, y means: an exact legal target, then another own piece,
  // then the closest legal target.
  chess::Square aim(int x, int y) const {
    const chess::Square exact = squareAt(x, y);
    if (match.canReach(exact)) return exact;
    if (exact != chess::NO_SQUARE) {
      const chess::Piece p = match.position().at(exact);
      if (p && chess::colorOf(p) == chess::Match::PLAYER) return exact;
    }
    chess::Square best = chess::NO_SQUARE;
    int closest = SNAP * SNAP + 1;
    for (int rank = 0; rank < 8; ++rank) for (int file = 0; file < 8; ++file) {
      const chess::Square s = chess::square(file, rank);
      const int dx = cell(s).cx() - x, dy = cell(s).cy() - y, d = dx * dx + dy * dy;
      if (d < closest && match.canReach(s)) { closest = d; best = s; }
    }
    return best;
  }

private:
  enum Button : uint8_t { None, Low, Yes, No, Retry, Exit, Promote };  // Promote + index
  bool asksToLeave = false, showsResult = false;
  bool onBoard = false, grabbed = false;  // finger on the board, still on a piece it has just selected
  int pressX = 0, pressY = 0;
  bool waiting = false, replied = false;
  uint8_t held = None;
  chess::Square aimed = chess::NO_SQUARE;
  uint32_t askedAt = 0;
  chess::SearchResult reply;

  void fresh() {
    asksToLeave = showsResult = waiting = replied = false;
    cancelTouch();
    dirty = true;
  }
  Event finished() {
    asksToLeave = false;
    cancelTouch();
    return Finished;
  }
  // A tap that only wobbles must select the piece, not move it.
  bool resting(int x, int y) const {
    const int dx = x - pressX, dy = y - pressY;
    return grabbed && dx * dx + dy * dy < DRAG * DRAG;
  }
  void setAim(chess::Square s) {
    if (s != aimed) dirty = true;
    aimed = s;
  }
  Button buttonAt(int x, int y) const {
    if (showsResult)
      return training::beginButton.hit(x, y) ? Retry : training::exitButton.hit(x, y) ? Exit : None;
    if (asksToLeave) return leaveYes.hit(x, y) ? Yes : leaveNo.hit(x, y) ? No : None;
    if (match.phase() == chess::Phase::Promotion)
      for (int i = 0; i < 4; ++i) if (promotion(i).hit(x, y)) return Button(Promote + i);
    return lowButton.hit(x, y) ? Low : None;
  }
  Event click(uint8_t button) {
    dirty = true;
    switch (button) {
      case Yes: case Exit: return Leave;
      case No: asksToLeave = false; return Tapped;
      case Retry: return Again;
      case Low:
        if (match.phase() == chess::Phase::Finished) showsResult = true;
        else if (match.cancelPromotion()) return Tapped;
        else if (!match.lastMove().valid()) return Leave;  // nothing to lose yet
        else asksToLeave = true;
        return Tapped;
      default:
        if (!match.promote(PROMOTIONS[button - Promote])) return Nothing;
        return match.phase() == chess::Phase::Finished ? finished() : Moved;
    }
  }
};
}
