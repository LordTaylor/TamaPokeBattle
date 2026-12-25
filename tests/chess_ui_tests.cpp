#include "chess_ui.h"
#include "pocket_pages.h"
#include <cassert>
#include <cstdio>

using namespace chessui;
using chess::Phase;
using chess::Square;

static Square at(const char *s) { return chess::square(s[0] - 'a', s[1] - '1'); }
static uint16_t pixels[466 * 466 + 2];
static View view{pixels + 1};
static void intact() { assert(pixels[0] == 12345 && pixels[466 * 466 + 1] == 12345); }

// Answers with a prepared move, or searches for real.
struct Engine {
  bool busy = false, ready = false;
  int asked = 0;
  chess::Move next;
  chess::SearchResult result;
  bool idle() const { return !busy; }
  void submit(const chess::SearchRequest &r) {
    ++asked;
    busy = ready = true;
    if (next.valid()) { result = {}; result.move = next; result.ticket = r.ticket; }
    else {
      static chess::Search search;
      chess::SearchHooks hooks;
      hooks.nodeLimit = 2000;
      result = search.run(r, hooks);
    }
    next = {};
  }
  bool poll(chess::SearchResult &out) {
    if (!ready) return false;
    out = result;
    busy = ready = false;
    return true;
  }
};

static Game::Event tap(Game &g, int x, int y) {
  const auto pressed = g.press(x, y);
  const auto released = g.release(x, y);
  return released == Game::Nothing ? pressed : released;
}
static Game::Event tap(Game &g, Rect r) { return tap(g, r.cx(), r.cy()); }
static Game::Event tap(Game &g, const char *s) { return tap(g, cell(at(s))); }
static Game::Event settle(Game &g, Engine &e) {
  static uint32_t now = 0xfffff000;  // crosses the clock wrap
  for (int i = 0; i < 100; ++i) {
    now += 50;
    const auto event = g.tick(now, e);
    if (event != Game::Nothing) return event;
  }
  assert(false);
  return Game::Nothing;
}

static void inside(Rect r) {
  for (int x : {r.x + 6, r.x + r.w - 7}) for (int y : {r.y + 3, r.y + r.h - 4})
    assert((x - 233) * (x - 233) + (y - 233) * (y - 233) < 233 * 233);
}

static void testLayout() {
  for (int x : {board.x, board.x + board.w}) for (int y : {board.y, board.y + board.h})
    assert((x - 233) * (x - 233) + (y - 233) * (y - 233) < 233 * 233);
  for (int i = 0; i < 64; ++i) {
    const Square s = chess::square(i % 8, i / 8);
    const Rect r = cell(s);
    assert(squareAt(r.x, r.y) == s && squareAt(r.x + r.w - 1, r.y + r.h - 1) == s && squareAt(r.cx(), r.cy()) == s);
  }
  assert(squareAt(board.x - 1, 200) == chess::NO_SQUARE && squareAt(200, board.y + board.h) == chess::NO_SQUARE);
  assert(cell(at("a1")).y > cell(at("a8")).y && cell(at("a1")).x < cell(at("h1")).x);  // White at the bottom
  inside(lowButton);
  assert(lowButton.y > board.y + board.h);
  for (Rect r : std::initializer_list<Rect>{leaveYes, leaveNo, pages::moreGame(0), pages::moreGame(1), pages::moreGame(2), pages::left, pages::right}) inside(r);
  for (int i = 0; i < 4; ++i) inside(promotion(i));
  assert(pages::hit(pages::left.cx(), pages::left.cy(), pages::MORE, pages::moreGame) == -1);
}

static void testTapsAndDrags() {
  Game g;
  Engine e;
  g.start(chess::Easy, 7);
  assert(tap(g, "e5") == Game::Nothing && g.match.selected() == chess::NO_SQUARE);
  assert(tap(g, "e7") == Game::Nothing && g.match.selected() == chess::NO_SQUARE);  // not the player's
  assert(tap(g, "a1") == Game::Nothing && g.match.selected() == chess::NO_SQUARE);  // cannot move yet
  assert(tap(g, "e2") == Game::Picked && g.match.selected() == at("e2"));
  tap(g, "e2");
  assert(g.match.selected() == chess::NO_SQUARE);  // the second tap puts it down
  tap(g, "e2");
  assert(tap(g, "d2") == Game::Picked && g.match.selected() == at("d2"));
  tap(g, "h6");
  assert(g.match.selected() == chess::NO_SQUARE);
  // A finger just beside the target still means it, unless it is on another own piece.
  tap(g, "e2");
  const Rect e4 = cell(at("e4")), e3 = cell(at("e3"));
  assert(g.aim(e4.x - 5, e4.cy()) == at("e4") && g.aim(e4.cx(), e4.y - 5) == at("e4"));
  assert(g.aim(e4.x - 25, e4.cy()) == chess::NO_SQUARE);
  assert(g.aim(e3.x - 5, e3.y + e3.h + 2) == at("d2"));
  // A tap near the edge that drifts onto the next square only selects.
  tap(g, "h6");
  const Rect e2 = cell(at("e2"));
  assert(g.press(e2.cx(), e2.y + 1) == Game::Picked);
  g.drag(e2.cx(), e2.y - 6);
  assert(g.hover() == at("e2") && g.release(e2.cx(), e2.y - 9) == Game::Nothing);
  assert(g.match.phase() == Phase::PlayerTurn && g.match.selected() == at("e2"));
  // Slide to correct the target, the move is made on release.
  assert(g.press(e3.cx(), e3.cy()) == Game::Nothing && g.hover() == at("e3"));
  g.dirty = false;
  g.drag(e3.cx() + 1, e3.cy());
  assert(!g.dirty);
  g.drag(e4.cx(), e4.cy());
  assert(g.dirty && g.hover() == at("e4") && g.match.phase() == Phase::PlayerTurn);
  assert(g.release(e4.cx(), e4.cy()) == Game::Moved && g.thinking() && g.hover() == chess::NO_SQUARE);
  assert(tap(g, "d2") == Game::Nothing);  // not while the engine thinks
  e.next = {at("e7"), at("e5")};
  assert(settle(g, e) == Game::Replied && g.match.position().at(at("e5")) && e.asked == 1);
  // Press a piece and drag it straight to its target.
  const Rect g1 = cell(at("g1")), f3 = cell(at("f3"));
  assert(g.press(g1.cx(), g1.cy()) == Game::Picked);
  g.drag(f3.cx(), f3.cy());
  assert(g.release(f3.cx(), f3.cy()) == Game::Moved);
  // A press during the engine's turn must not turn into a move when it answers in between.
  const Rect d2 = cell(at("d2"));
  assert(g.press(d2.cx(), d2.cy()) == Game::Nothing);
  settle(g, e);
  assert(g.release(d2.cx(), d2.cy()) == Game::Nothing && g.match.selected() == chess::NO_SQUARE);
  // A touch that was cut off does nothing later.
  tap(g, "d2");
  g.press(cell(at("d3")).cx(), cell(at("d3")).cy());
  g.cancelTouch();
  assert(g.release(cell(at("d3")).cx(), cell(at("d3")).cy()) == Game::Nothing && g.match.phase() == Phase::PlayerTurn);
}

static void testEngineTurn() {
  Game g;
  Engine e;
  g.start(chess::Normal, 1);
  tap(g, "e2"); tap(g, "e4");
  e.busy = true;  // still winding down an older search
  assert(g.tick(1000, e) == Game::Nothing && e.asked == 0);
  e.busy = false;
  e.next = {at("a1"), at("a8")};  // a move that is not legal is asked for again
  g.tick(1000, e);
  assert(e.asked == 1 && g.tick(1100, e) == Game::Nothing && g.tick(1599, e) == Game::Nothing && g.thinking());
  assert(g.tick(1600, e) == Game::Nothing && g.thinking());
  g.tick(1650, e);
  assert(e.asked == 2);
  assert(g.tick(2249, e) == Game::Nothing && g.tick(2250, e) == Game::Replied);
}

static void testLeaving() {
  Game g;
  Engine e;
  g.start(chess::Easy, 3);
  assert(tap(g, lowButton) == Game::Leave);  // no question before the first move
  tap(g, "e2"); tap(g, "e4");
  assert(tap(g, lowButton) == Game::Tapped && g.leaving());
  assert(tap(g, "d2") == Game::Nothing);
  settle(g, e);  // the engine may answer behind the question
  assert(g.leaving() && g.match.phase() == Phase::PlayerTurn);
  assert(g.press(leaveYes.cx(), leaveYes.cy()) == Game::Nothing && g.release(leaveNo.cx(), leaveNo.cy()) == Game::Nothing);
  assert(tap(g, leaveNo) == Game::Tapped && !g.leaving());
  tap(g, lowButton);
  assert(tap(g, leaveYes) == Game::Leave);
}

static void testPromotion() {
  for (int i = 0; i < 4; ++i) {
    Game g;
    assert(g.restore("7k/P7/8/8/8/8/8/K7 w - - 0 1", chess::Easy, 1));
    tap(g, "a7"); tap(g, "a8");
    assert(g.match.phase() == Phase::Promotion);
    assert(tap(g, lowButton) == Game::Tapped && g.match.phase() == Phase::PlayerTurn && !g.leaving());
    tap(g, "a7"); tap(g, "a8");
    assert(tap(g, "h1") == Game::Nothing && g.match.phase() == Phase::Promotion);
    tap(g, promotion(i));
    assert(chess::typeOf(g.match.position().at(at("a8"))) == PROMOTIONS[i]);
  }
}

static void testEndings() {
  Game g;
  Engine e;
  assert(g.restore("6k1/5ppp/8/8/8/8/8/R6K w - - 0 1", chess::Hard, 1));
  tap(g, "a1");
  assert(tap(g, "a8") == Game::Finished && !g.summary());  // the board stays, to see the mate
  assert(tap(g, "a8") == Game::Nothing);
  assert(tap(g, lowButton) == Game::Tapped && g.summary());
  assert(g.tick(1, e) == Game::Nothing && e.asked == 0);
  assert(tap(g, training::beginButton) == Game::Again && tap(g, training::exitButton) == Game::Leave);
  g.start(chess::Easy, 9);
  assert(!g.summary() && g.match.phase() == Phase::PlayerTurn);
  // Mated while the player is being asked about leaving.
  Game lost;
  assert(lost.restore("r5k1/8/8/8/8/8/5PPP/4R2K w - - 0 1", chess::Easy, 1));
  tap(lost, "e1"); tap(lost, "d1");
  tap(lost, lowButton);
  e.next = {at("a8"), at("a1")};
  settle(lost, e);
  tap(lost, leaveNo);
  tap(lost, "d1"); tap(lost, "c1");
  tap(lost, lowButton);
  e.next = {at("a1"), at("c1")};
  assert(lost.leaving() && settle(lost, e) == Game::Finished && !lost.leaving());
  assert(lost.match.outcome() == chess::Outcome::Loss);
}

static void actor(int x, int y, int size, int) { assert(x > 0 && x < 466 && y > size && y < 466); }

// Every screen in every language keeps its text inside the round glass and the buffer intact.
static void testPaint() {
  const char *ends[] = {
    "7k/5Q2/6K1/8/8/8/8/8 b - - 0 1",      // stalemate
    "7k/6Q1/6K1/8/8/8/8/8 b - - 0 1",      // mate
    "7k/8/6K1/8/8/8/8/8 w - - 0 1",        // material
    "7k/8/6K1/8/8/8/8/R7 b - - 100 90",    // 50 moves
  };
  for (int l = 0; l < LANG_COUNT; ++l) {
    gLang = (Lang)l;
    Game g;
    g.start(chess::Easy, 5);
    drawPlay(view, g);
    tap(g, "e2");
    g.press(cell(at("e4")).cx(), cell(at("e4")).cy());
    drawPlay(view, g);
    const Rect e4 = cell(at("e4"));
    assert(view.fb[(e4.y + 2) * 466 + e4.x + 2] == cream);  // the aimed square is framed
    assert(view.fb[cell(at("e2")).y * 466 + cell(at("e2")).x] == gold);
    g.release(cell(at("e4")).cx(), cell(at("e4")).cy());
    drawPlay(view, g);
    tap(g, lowButton);
    drawPlay(view, g);
    assert(g.restore("4k3/P7/8/8/8/8/4r3/4K3 w - - 0 1", chess::Easy, 1));
    drawPlay(view, g);
    assert(view.fb[cell(at("e1")).y * 466 + cell(at("e1")).x] == danger);
    assert(g.restore("7k/P7/8/8/8/8/8/K7 w - - 0 1", chess::Easy, 1));
    tap(g, "a7"); tap(g, "a8");
    drawPlay(view, g);
    for (const char *fen : ends) {
      assert(g.restore(fen, chess::Easy, 1) && g.match.phase() == Phase::Finished);
      drawPlay(view, g);
      tap(g, lowButton);
      drawSummary(view, g, actor, 4, 20);
    }
    const char *names[pages::MORE] = {W(W_CHESS), W(W_BOAT_GAME), W(W_SACK_GAME)};
    pages::moreGames(view, names, [&](int i, int x, int y) {
      if (i) training::icon(view, i == 1 ? training::Boat : training::Sack, x, y);
      else drawPiece(view, chess::piece(chess::White, chess::Knight), x, y, 2 * PIECE_SIZE - 8);
    });
    intact();
    for (int id = W_CHESS; id <= W_CONTINUE; ++id) {
      int width = 0;
      for (const char *p = W((WorldText)id); *p;) {
        const Glyph &glyph = nextGlyph(p);
        assert(glyph.code != '?' || strchr(W((WorldText)id), '?'));
        width += glyph.width;
      }
      assert(width * 17 / 24 < 330);  // readable without shrinking below size 17
    }
  }
  for (int cx : {0, 465}) for (int cy : {0, 465}) drawPiece(view, chess::piece(chess::Black, chess::Queen), cx, cy, 72);
  intact();
}

// The player's side moved by taps only, against the real engine, until the game ends.
static void testWholeGames() {
  int finished = 0;
  uint32_t random = 77;
  for (int round = 0; round < 6; ++round) {
    Game g;
    Engine e;
    g.start(chess::Level(round % 3), round + 1);
    bool over = false;
    for (int turn = 0; turn < 400 && !over; ++turn) {
      chess::Position pos = g.match.position();
      chess::Move moves[chess::MAX_MOVES];
      const int count = chess::legalMoves(pos, moves);
      assert(count);
      random = random * 1103515245 + 12345;
      const chess::Move m = moves[(random >> 8) % count];
      tap(g, cell(m.from));
      auto event = tap(g, cell(m.to));
      if (g.match.phase() == Phase::Promotion) event = tap(g, promotion(0));
      assert(event == Game::Moved || event == Game::Finished);
      if (event != Game::Finished) event = settle(g, e);
      over = event == Game::Finished;
    }
    finished += over;
  }
  assert(finished == 6);
}

int main() {
  pixels[0] = pixels[466 * 466 + 1] = 12345;
  testLayout();
  testTapsAndDrags();
  testEngineTurn();
  testLeaving();
  testPromotion();
  testEndings();
  testPaint();
  testWholeGames();
  puts("chess screen ok");
}
