// Chess between two boards over a radio that loses, doubles and reorders packets.
#include "chess_link.h"
#include "dex.h"
#include "chess_table.h"
#include <cassert>
#include <cstdio>
#include <deque>
#include <random>
#include <vector>

using chess::Match;
using chess::Phase;
static std::mt19937 rng(11);

struct Node;
struct Ether {
  std::vector<Node *> nodes;
  int loss = 0, twice = 0, mix = 0;  // percent
};
struct Node : PvpLink {
  Ether &air;
  uint8_t mac[6] = {};
  std::deque<PvpInPacket> q;
  bool on = false, deaf = false;
  int sends = 0;
  Node(Ether &a, uint8_t id) : air(a) { mac[5] = id; a.nodes.push_back(this); }
  bool start(uint8_t *out) override { memcpy(out, mac, 6); return on = true; }
  void stop() override { on = false; q.clear(); }
  bool running() const override { return on; }
  bool send(const PvpOutPacket &p) override {
    ++sends;
    for (Node *n : air.nodes) {
      if (n == this || !n->on || deaf || n->deaf || (!p.broadcast && memcmp(p.mac, n->mac, 6))) continue;
      PvpInPacket f;
      if (!pvpInPacketFrom(mac, p.data, p.len, f) || int(rng() % 100) < air.loss) continue;
      n->q.push_back(f);
      if (int(rng() % 100) < air.twice) n->q.push_back(f);
      if (int(rng() % 100) < air.mix && n->q.size() > 1) std::swap(n->q[n->q.size() - 1], n->q[n->q.size() - 2]);
    }
    return true;
  }
  bool receive(PvpInPacket &f) override {
    if (q.empty()) return false;
    f = q.front();
    q.pop_front();
    return true;
  }
};

// One board: the link and the game, wired the way the firmware does it.
struct Board {
  Node node;
  ChessLink link{node};
  chessui::Game game;
  int heard = 0;
  Board(Ether &air, uint8_t id) : node(air, id) {}
  void tick(uint32_t now) {
    if (link.state() == ChessLink::Leaving) { link.tickGoodbye(now); return; }
    const auto e = link.tick(now, game.match);
    if (e == ChessLink::Started) game.startVersus(link.color());
    if (e == ChessLink::Moved) { ++heard; game.opponentActed(); }
  }
  bool myTurn() const { return link.state() == ChessLink::Play && game.match.versus() && game.match.phase() == Phase::PlayerTurn; }
  bool over() const { return game.match.versus() && game.match.phase() == Phase::Finished; }
  void move(const char *text) {
    assert(myTurn() && game.match.select(chess::square(text[0] - 'a', text[1] - '1')));
    assert(game.match.play(chess::square(text[2] - 'a', text[3] - '1')));
  }
  void anyMove() {
    chess::Position pos = game.match.position();
    chess::Move m[chess::MAX_MOVES];
    const int count = chess::legalMoves(pos, m);
    const chess::Move pick = m[rng() % count];
    assert(game.match.select(pick.from) && game.match.play(pick.to));
    if (game.match.phase() == Phase::Promotion) assert(game.match.promote(pick.promotion));
  }
};

struct Pair {
  Ether air;
  Board a{air, 1}, b{air, 2};
  uint32_t t = 0xfffff000;  // crosses the clock wrap
  void run(uint32_t ms) { for (uint32_t i = 0; i < ms; i += 50, t += 50) { a.tick(t); b.tick(t); } }
  void meet(uint32_t na = 1001, uint32_t nb = 2002) {
    assert(a.link.begin(25, "ANNA", na, t) && b.link.begin(4, "OLEK", nb, t));
    run(1000);
    assert(a.link.state() == ChessLink::Offer && b.link.state() == ChessLink::Offer);
    a.link.confirm();
    run(500);
    assert(a.link.state() == ChessLink::Ready && b.link.state() == ChessLink::Offer);  // one yes is not enough
    b.link.confirm();
    run(500);
    assert(a.link.state() == ChessLink::Play && b.link.state() == ChessLink::Play);
  }
  Board &white() { return a.link.color() == chess::White ? a : b; }
  Board &black() { return a.link.color() == chess::White ? b : a; }
  void play(std::initializer_list<const char *> moves) {
    bool w = white().game.match.phase() == Phase::PlayerTurn;
    for (const char *m : moves) {
      (w ? white() : black()).move(m);
      run(300);
      w = !w;
    }
  }
  void shuffle(int plies) {  // quiet moves that repeat no position three times
    static const char *const w[] = {"b1c3", "g1f3", "a2a3", "h2h3", "b2b3", "g2g3", "d2d3", "e2e3", "a1b1", "h1g1", "b1a1", "g1h1"};
    static const char *const l[] = {"b8c6", "g8f6", "a7a6", "h7h6", "b7b6", "g7g6", "d7d6", "e7e6", "a8b8", "h8g8", "b8a8", "g8h8"};
    for (int i = 0; i < plies; ++i) play({i % 2 ? l[i / 2] : w[i / 2]});
  }
};

static void testMeeting() {
  int whites = 0;
  for (int i = 0; i < 40; ++i) {
    Pair p;
    p.meet(1 + rng() % 100000, 200000 + rng() % 100000);
    assert(p.a.link.color() != p.b.link.color() && p.a.link.code() == p.b.link.code());
    assert(p.a.link.partnerSpecies() == 4 && p.b.link.partnerSpecies() == 25);
    assert(!strcmp(p.a.link.partner(), "OLEK") && !strcmp(p.b.link.partner(), "ANNA"));
    assert(p.white().myTurn() && !p.black().myTurn() && p.black().game.othersTurn() && !p.black().game.thinking());
    whites += p.a.link.color() == chess::White;
  }
  assert(whites > 8 && whites < 32);  // colours are drawn, not fixed
}

static void testEastBlueAtTheTable() {
  Pair p;
  assert(!p.a.link.begin(PET_COUNT + 1, "ANNA", 1, p.t));
  assert(p.a.link.begin(EAST_FIRST, "ANNA", 1001, p.t) && p.b.link.begin(PET_COUNT, "OLEK", 2002, p.t));
  p.run(1000);
  assert(p.a.link.partnerSpecies() == PET_COUNT && p.b.link.partnerSpecies() == EAST_FIRST);
}

static void testMateAndRematch() {
  Pair p;
  p.meet();
  p.play({"f2f3", "e7e5", "g2g4", "d8h4"});
  assert(p.white().game.match.outcome() == chess::Outcome::Loss && p.black().game.match.outcome() == chess::Outcome::Win);
  assert(p.white().game.match.ending() == chess::Ending::Checkmate);
  p.run(ChessLink::LINGER_MS + 1000);
  assert(!p.a.link.active() && !p.b.link.active() && p.a.link.state() == ChessLink::Play);  // the radio goes off by itself
  p.meet(77, 78);
  assert(!p.a.over() && !p.b.over() && p.a.game.match.plies() == 0);
  // One wants to play again while the other still looks at the board.
  p.play({"f2f3", "e7e5", "g2g4", "d8h4"});
  assert(p.a.link.begin(25, "ANNA", 501, p.t));
  p.run(3000);
  assert(p.a.link.state() == ChessLink::Search && p.b.over());
  assert(p.b.link.begin(4, "OLEK", 502, p.t));
  p.run(1000);
  assert(p.a.link.state() == ChessLink::Offer && p.b.link.state() == ChessLink::Offer);
}

static void testWholeGamesOverBadRadio() {
  int ended = 0;
  for (int round = 0; round < 30; ++round) {
    Pair p;
    p.air.loss = 35, p.air.twice = 25, p.air.mix = 25;
    Board third(p.air, 3);
    assert(p.a.link.begin(25, "ANNA", 1 + rng(), p.t) && p.b.link.begin(4, "OLEK", 1 + rng(), p.t));
    bool joined = false;
    for (int step = 0; step < 400000 && !(p.a.over() && p.b.over()); ++step, p.t += 50) {
      for (Board *x : {&p.a, &p.b}) {
        x->tick(p.t);
        assert(x->link.state() <= ChessLink::Play);
        x->link.confirm();
        if (x->myTurn()) x->anyMove();
      }
      if (!joined && p.a.link.paired() && p.b.link.paired()) joined = third.link.begin(7, "OBCY", 777, p.t);
      if (joined) third.tick(p.t);
      const int d = int(p.a.game.match.plies()) - int(p.b.game.match.plies());
      assert(d >= -1 && d <= 1);
    }
    assert(p.a.over() && p.b.over() && !third.link.paired());
    assert(p.a.game.match.plies() == p.b.game.match.plies() && p.a.game.match.ending() == p.b.game.match.ending());
    assert(p.a.game.match.position().hash() == p.b.game.match.position().hash());
    const auto x = p.a.game.match.outcome(), y = p.b.game.match.outcome();
    assert(x == chess::Outcome::Draw ? y == x : (x == chess::Outcome::Win) == (y == chess::Outcome::Loss));
    ++ended;
  }
  assert(ended == 30);
}

static void testLeaving() {
  {  // early: called off for both
    Pair p;
    p.meet();
    p.play({"e2e4", "e7e5"});
    assert(!p.a.game.leavingLoses());
    p.a.link.leave(p.t);
    p.run(1000);
    assert(p.b.link.state() == ChessLink::Cancel && !p.b.over() && !p.a.link.active() && !p.b.link.active());
  }
  {  // later: the one who stays wins
    Pair p;
    p.meet();
    p.shuffle(Match::RESIGN_PLIES);
    assert(p.a.game.leavingLoses());
    p.a.link.leave(p.t);
    p.run(1000);
    assert(p.b.over() && p.b.game.match.outcome() == chess::Outcome::Win && p.b.game.match.ending() == chess::Ending::Resigned);
  }
  {  // the mating move was lost, but the goodbye carries it
    Pair p;
    p.meet();
    p.play({"f2f3", "e7e5", "g2g4"});
    p.white().node.deaf = true;
    p.black().move("d8h4");
    p.run(500);
    assert(!p.white().over());
    p.white().node.deaf = false;
    Board &w = p.white();
    p.black().link.leave(p.t);
    p.run(1000);
    assert(w.over() && w.game.match.outcome() == chess::Outcome::Loss);
  }
  {  // leaving after the end changes nothing
    Pair p;
    p.meet();
    p.play({"f2f3", "e7e5", "g2g4", "d8h4"});
    Board &w = p.white();
    p.black().link.leave(p.t);
    p.run(1000);
    assert(w.game.match.outcome() == chess::Outcome::Loss && w.link.state() == ChessLink::Play && !w.link.active());
  }
  {  // at the table
    Pair p;
    p.a.link.begin(25, "ANNA", 5, p.t);
    p.b.link.begin(4, "OLEK", 6, p.t);
    p.run(1000);
    p.a.link.leave(p.t);
    p.run(1000);
    assert(p.b.link.state() == ChessLink::Cancel);
  }
}

static void testSilence() {
  Pair p;
  p.meet();
  p.play({"e2e4"});
  p.a.node.deaf = true;
  p.run(ChessLink::SILENT_MS + 1000);
  assert(p.a.link.partnerSilent(p.t) && p.b.link.partnerSilent(p.t));
  p.black().move("e7e5");  // moves can be made meanwhile
  p.run(60000);
  assert(p.a.link.state() == ChessLink::Play);
  p.a.node.deaf = false;
  p.run(500);
  assert(!p.a.link.partnerSilent(p.t) && p.white().myTurn() && p.white().game.match.plies() == 2);
  p.b.node.on = false;  // switched off for good
  p.run(ChessLink::LOST_MS + 1000);
  assert(p.a.link.state() == ChessLink::Lost && !p.a.link.active() && !p.a.over());

  Pair idle;
  idle.meet();
  idle.run(ChessLink::IDLE_MS - 10000);
  assert(idle.a.link.state() == ChessLink::Play);  // thinking takes as long as it takes
  idle.run(20000);
  assert(idle.a.link.state() == ChessLink::Cancel && !idle.a.link.active() && !idle.b.link.active());

  Pair alone;
  alone.a.link.begin(25, "ANNA", 5, alone.t);
  alone.run(ChessLink::SEARCH_MS + 1000);
  assert(alone.a.link.state() == ChessLink::Cancel && !alone.a.node.on);
}

static void testBadFrames() {
  Pair p;
  p.meet();
  // Neither a move that is not legal nor a different board is taken over.
  Match m = p.black().game.match;
  assert(!m.opponentMove({chess::square(4, 1), chess::square(4, 4), chess::NoPiece}, 0));
  assert(!m.opponentMove({chess::square(4, 1), chess::square(4, 3), chess::NoPiece}, 12345) && m.plies() == 0);
  chess::SearchRequest request;
  assert(!m.request(request) && !m.answer(m.ticket(), {chess::square(4, 1), chess::square(4, 3), chess::NoPiece}));
  Match white = p.white().game.match;
  assert(!white.opponentMove({chess::square(4, 1), chess::square(4, 3), chess::NoPiece}, 0));  // not its turn
  for (int i = 0; i < 20000; ++i) {
    uint8_t raw[PVP_MAX_PACKET];
    for (uint8_t &x : raw) x = uint8_t(rng());
    memcpy(raw, &PVP_MAGIC, 2);
    raw[2] = 0xF4;
    raw[3] = ChessLink::VERSION;
    PvpInPacket f;
    if (pvpInPacketFrom(p.b.node.mac, raw, 1 + rng() % sizeof raw, f)) p.a.node.q.push_back(f);
    if (i % 8 == 0) p.a.tick(p.t);
  }
  p.run(500);
  assert(p.a.link.state() == ChessLink::Play && p.a.game.match.plies() == 0);
  p.play({"e2e4", "e7e5"});

  Pair odd;
  odd.a.link.begin(25, "ANNA", 5, odd.t);
  uint8_t raw[12] = {};
  memcpy(raw, &PVP_MAGIC, 2);
  raw[2] = 0xF4;
  raw[3] = ChessLink::VERSION + 1;
  PvpInPacket f;
  assert(pvpInPacketFrom(odd.b.node.mac, raw, sizeof raw, f));
  odd.a.node.q.push_back(f);
  odd.run(100);
  assert(odd.a.link.state() == ChessLink::Update);

  Pair busy;
  busy.a.node.on = true;  // a trade has the radio
  assert(!busy.a.link.begin(25, "ANNA", 5, busy.t) && !busy.a.link.active());
  busy.a.link.leave(busy.t);
  assert(busy.a.node.on);
}

// Black sees the board turned round and touches what it sees.
static void testBlackTouch() {
  using namespace chessui;
  for (int i = 0; i < 64; ++i) {
    const auto s = chess::square(i % 8, i / 8);
    const Rect r = cell(s, chess::Black);
    assert(squareAt(r.x, r.y, chess::Black) == s && squareAt(r.x + r.w - 1, r.y + r.h - 1, chess::Black) == s);
  }
  Game g;
  g.startVersus(chess::Black);
  chess::Position pos;
  chess::Undo undo;
  const chess::Move e4{chess::square(4, 1), chess::square(4, 3), chess::NoPiece};
  const auto tap = [&](const char *s) {
    const Rect r = cell(chess::square(s[0] - 'a', s[1] - '1'), chess::Black);
    const auto pressed = g.press(r.cx(), r.cy()), released = g.release(r.cx(), r.cy());
    return released == Game::Nothing ? pressed : released;
  };
  assert(tap("e7") == Game::Nothing);  // White moves first
  pos.make(e4, undo);
  assert(g.match.opponentMove(e4, uint32_t(pos.hash())) && g.opponentActed() == Game::Replied);
  assert(tap("e2") == Game::Nothing && tap("e7") == Game::Picked && tap("e5") == Game::Moved && g.othersTurn());
  assert(g.press(lowButton.cx(), lowButton.cy()) == Game::Nothing && g.release(lowButton.cx(), lowButton.cy()) == Game::Tapped);
  assert(g.leaving());
}

static void testMenu() {
  using namespace chessui;
  for (int i = 0; i < MENU_ROWS; ++i) {
    const Rect r = menuRow(i);
    assert(menuHit(r.cx(), r.cy()) == i && menuHit(r.cx(), r.y + r.h - 1) == i && r.y + r.h < training::exitButton.y);
    for (int x : {r.x + 6, r.x + r.w - 7}) for (int y : {r.y + 6, r.y + r.h - 7})
      assert((x - 233) * (x - 233) + (y - 233) * (y - 233) < 233 * 233);
  }
  assert(menuHit(training::exitButton.cx(), training::exitButton.cy()) < 0);
}

static uint16_t pixels[466 * 466 + 2];
static void testPaint() {
  using namespace chessui;
  pixels[0] = pixels[466 * 466 + 1] = 12345;
  View v{pixels + 1};
  const auto portrait = [](int16_t species, int x, int y, int size) { assert(species > 0 && x > size && y > size && x < 466 - size); };
  const auto actor = [](int, int, int, int) {};
  for (int l = 0; l < LANG_COUNT; ++l) {
    gLang = (Lang)l;
    Pair p;
    drawTable(v, p.a.link, portrait);
    p.a.link.begin(25, "", 5, p.t);
    drawTable(v, p.a.link, portrait);
    p.b.link.begin(4, "WWWWWWWWWW", 6, p.t);
    p.run(1000);
    assert(canAccept(p.a.link));
    drawTable(v, p.a.link, portrait);
    p.a.link.confirm();
    assert(!canAccept(p.a.link));
    drawTable(v, p.a.link, portrait);
    p.b.link.confirm();
    p.run(1000);
    Board &black = p.black();
    drawPlay(v, black.game);
    black.game.setPartnerSilent(true);
    drawPlay(v, black.game);
    p.shuffle(Match::RESIGN_PLIES);
    black.game.press(lowButton.cx(), lowButton.cy());
    black.game.release(lowButton.cx(), lowButton.cy());
    assert(black.game.leaving() && black.game.leavingLoses());
    drawPlay(v, black.game);
    p.white().link.leave(p.t);
    p.run(1000);
    assert(black.over());
    drawPlay(v, black.game);
    drawSummary(v, black.game, actor, 2, 20);
    drawMenu(v);
    for (int id = W_TWO_PLAYERS; id <= W_LEAVER_LOSES; ++id) {
      int width = 0;
      for (const char *c = W((WorldText)id); *c;) {
        const Glyph &glyph = nextGlyph(c);
        assert(glyph.code != '?');
        width += glyph.width;
      }
      assert(width * 17 / 24 < 300);
    }
  }
  assert(pixels[0] == 12345 && pixels[466 * 466 + 1] == 12345);
}

int main() {
  testMeeting();
  testEastBlueAtTheTable();
  testMateAndRematch();
  testWholeGamesOverBadRadio();
  testLeaving();
  testSilence();
  testBadFrames();
  testBlackTouch();
  testMenu();
  testPaint();
  puts("chess over radio ok");
}
