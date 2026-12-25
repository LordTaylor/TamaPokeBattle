// Chess rules, engine and the flow of a game.
#include <cstring>
#include <iostream>
#include <memory>
#include <string>

#include "chess_eval.h"
#include "chess_match.h"

using namespace chess;

static int failures = 0;
#define EXPECT_TRUE(expr) do { \
  if (!(expr)) { std::cerr << "FAIL " << __FILE__ << ":" << __LINE__ << ": " << #expr << "\n"; failures++; } \
} while (0)
#define EXPECT_EQ(actual, expected) do { \
  auto a_ = (actual); auto e_ = (expected); \
  if (!(a_ == e_)) { std::cerr << "FAIL " << __FILE__ << ":" << __LINE__ << ": " << #actual << " is " << +a_ << ", expected " << +e_ << "\n"; failures++; } \
} while (0)

static Square at(const char *name) { return square(name[0] - 'a', name[1] - '1'); }
static Move move(const char *text) {
  PieceType promotion = NoPiece;
  if (text[4]) promotion = text[4] == 'q' ? Queen : text[4] == 'r' ? Rook : text[4] == 'b' ? Bishop : Knight;
  return {at(text), at(text + 2), promotion};
}
static Position fen(const char *text) {
  Position p;
  if (!p.fromFen(text)) { std::cerr << "FAIL bad FEN: " << text << "\n"; failures++; }
  return p;
}
static bool legal(Position p, const char *text) {
  Move moves[MAX_MOVES];
  const int n = legalMoves(p, moves);
  for (int i = 0; i < n; ++i) if (moves[i] == move(text)) return true;
  return false;
}

// --- Rules ---

static bool same(const Position &a, const Position &b) {
  for (int s = 0; s < 128; ++s) if (onBoard(s) && a.at(Square(s)) != b.at(Square(s))) return false;
  return a.hash() == b.hash() && a.side() == b.side() && a.enPassant() == b.enPassant() &&
         a.quietPlies() == b.quietPlies() && a.king(White) == b.king(White) && a.king(Black) == b.king(Black);
}

static uint64_t perft(Position &p, int depth) {
  Move moves[MAX_MOVES];
  const int n = legalMoves(p, moves);
  if (depth == 1) return n;
  uint64_t total = 0;
  for (int i = 0; i < n; ++i) {
    const Position before = p;
    Undo undo;
    p.make(moves[i], undo);
    total += perft(p, depth - 1);
    p.unmake(moves[i], undo);
    if (!same(p, before)) { failures++; std::cerr << "FAIL unmake does not restore the position\n"; return 0; }
  }
  return total;
}

static void testMoveCounts() {
  // Published counts, https://www.chessprogramming.org/Perft_Results
  struct { const char *fen; int depth; uint64_t nodes; } cases[] = {
    {"rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1", 4, 197281},
    {"r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1", 3, 97862},
    {"8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1", 5, 674624},
    {"r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1", 4, 422333},
    {"rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8", 3, 62379},
    {"r4rk1/1pp1qppp/p1np1n2/2b1p1B1/2B1P1b1/P1NP1N2/1PP1QPPP/R4RK1 w - - 0 10", 3, 89890},
  };
  for (const auto &c : cases) {
    Position p = fen(c.fen);
    EXPECT_EQ(perft(p, c.depth), c.nodes);
  }
}

// The running hash must match one computed from scratch after any kind of move.
static void testHash() {
  Position p = fen("r3k2r/8/8/8/3pP3/8/P6P/R3K2R b KQkq e3 0 1");
  Undo undo;
  p.make(move("d4e3"), undo);
  EXPECT_EQ(p.hash(), fen("r3k2r/8/8/8/8/4p3/P6P/R3K2R w KQkq - 0 2").hash());
  p.make(move("e1c1"), undo);
  EXPECT_EQ(p.hash(), fen("r3k2r/8/8/8/8/4p3/P6P/2KR3R b kq - 1 2").hash());
  p.make(move("h8h2"), undo);
  EXPECT_EQ(p.hash(), fen("r3k3/8/8/8/8/4p3/P6r/2KR3R w q - 0 3").hash());
}

static void testSpecialMoves() {
  const char *castle = "r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 0 1";
  EXPECT_TRUE(legal(fen(castle), "e1g1") && legal(fen(castle), "e1c1"));
  EXPECT_TRUE(!legal(fen("4kr2/8/8/8/8/8/8/R3K2R w KQ - 0 1"), "e1g1"));  // through check
  EXPECT_TRUE(legal(fen("4kr2/8/8/8/8/8/8/R3K2R w KQ - 0 1"), "e1c1"));
  EXPECT_TRUE(!legal(fen("4k1r1/8/8/8/8/8/8/R3K2R w KQ - 0 1"), "e1g1"));  // into check
  EXPECT_TRUE(!legal(fen("4r1k1/8/8/8/8/8/8/R3K2R w KQ - 0 1"), "e1g1"));  // out of check
  EXPECT_TRUE(legal(fen("1r2k3/8/8/8/8/8/8/R3K2R w KQ - 0 1"), "e1c1"));  // only the rook passes b1
  EXPECT_TRUE(!legal(fen("4k3/8/8/8/8/8/8/RN2K2R w KQ - 0 1"), "e1c1"));
  EXPECT_TRUE(!legal(fen("4k3/8/8/8/8/8/8/R3K2R w - - 0 1"), "e1g1"));

  Position rookTaken = fen("4k3/8/8/8/8/8/6b1/R3K2R b KQ - 0 1");
  Undo undo;
  rookTaken.make(move("g2h1"), undo);
  EXPECT_TRUE(!rookTaken.canCastle(WhiteShort) && rookTaken.canCastle(WhiteLong));

  EXPECT_TRUE(legal(fen("4k3/8/8/3pP3/8/8/8/4K3 w - d6 0 1"), "e5d6"));
  EXPECT_TRUE(!legal(fen("4k3/8/8/3pP3/8/8/8/4K3 w - - 0 1"), "e5d6"));
  // Taking would remove both pawns from the rank and open it to the rook.
  EXPECT_TRUE(!legal(fen("4k3/8/8/K2pP2r/8/8/8/8 w - d6 0 1"), "e5d6"));

  Position corner = fen("1r2k3/P7/8/8/8/8/8/4K3 w - - 0 1");
  for (const char *m : {"a7a8q", "a7a8r", "a7a8b", "a7a8n", "a7b8q", "a7b8n"}) EXPECT_TRUE(legal(corner, m));
  EXPECT_TRUE(!legal(corner, "a7a8"));
}

static void testMaterialAndFen() {
  for (const char *draw : {"4k3/8/8/8/8/8/8/4K3 w - - 0 1", "4k3/8/8/8/8/8/8/4KN2 w - - 0 1", "4k3/8/8/8/8/8/8/4KB2 w - - 0 1",
                           "4kb2/8/8/8/8/8/8/2B1K3 w - - 0 1"}) EXPECT_TRUE(fen(draw).insufficientMaterial());
  for (const char *play : {"4k3/8/8/8/8/8/P7/4K3 w - - 0 1", "4k3/8/8/8/8/8/8/3NKN2 w - - 0 1", "4k3/8/8/8/8/8/8/2B1KB2 w - - 0 1",
                           "4kn2/8/8/8/8/8/8/4KB2 w - - 0 1"}) EXPECT_TRUE(!fen(play).insufficientMaterial());
  Position p;
  for (const char *bad : {"", "8/8/8/8/8/8/8/8 w - - 0 1", "4k3/8/8/8/8/8/8/4K3", "4k3/8/8/8/8/8/8/4K2 w - - 0 1", "4k3/9/8/8/8/8/8/4K3 w - - 0 1",
                          "4k3/8/8/8/8/8/8/4K2P w - - 0 1", "4k3/8/8/8/8/8/8/4R1K1 w - - 0 1", "4k3/8/8/8/8/8/8/4K3 w -"}) {
    EXPECT_TRUE(!p.fromFen(bad));
    EXPECT_EQ(p.hash(), Position().hash());
  }
}

static void testEvaluation() {
  EXPECT_EQ(evaluate(Position()), 0);
  // Mirrored positions are worth the same to the side to move.
  EXPECT_EQ(evaluate(fen("4k3/p7/8/8/3N4/8/1PP5/4K3 w - - 0 1")), evaluate(fen("4k3/1pp5/8/3n4/8/8/P7/4K3 b - - 0 1")));
  const int passed = evaluate(fen("4k3/7p/P7/8/8/8/8/4K3 w - - 0 1")), stopped = evaluate(fen("4k3/1p6/P7/8/8/8/8/4K3 w - - 0 1"));
  EXPECT_TRUE(passed > stopped);
}

// --- Engine ---

static std::unique_ptr<Search> engine(new Search);
static uint32_t fakeTime = 0;
static int pauses = 0;

static uint32_t nextTicket = 1;

static SearchResult think(const Position &p, Level level, uint32_t seed = 1, SearchHooks hooks = {}) {
  auto request = std::make_unique<SearchRequest>();
  request->position = p;
  request->level = level;
  request->seed = seed;
  request->ticket = nextTicket;
  if (!hooks.millis && !hooks.nodeLimit) hooks.nodeLimit = 30000;
  return engine->run(*request, hooks);
}

static void testMates() {
  for (Level level : {Easy, Normal, Hard}) for (uint32_t seed = 1; seed <= 20; ++seed) {
    EXPECT_TRUE(think(fen("6k1/5ppp/8/8/8/8/8/R5K1 w - - 0 1"), level, seed).move == move("a1a8"));
  }
  // Mate in two: the king steps in, then the rook mates.
  for (Level level : {Normal, Hard}) {
    Position p = fen("7k/8/5K2/8/8/8/8/R7 w - - 0 1");
    const SearchResult first = think(p, level);
    EXPECT_EQ(first.score, MATE - 3);
  }
  // Mate still wins on the last move before the 50 move draw.
  EXPECT_TRUE(think(fen("6k1/5ppp/8/8/8/8/8/R5K1 w - - 99 80"), Hard).move == move("a1a8"));
}

static void testJudgement() {
  for (uint32_t seed = 1; seed <= 20; ++seed) {
    // A queen for free, and a pawn that is a trap.
    EXPECT_TRUE(think(fen("4k3/8/8/3q4/8/2N5/8/4K3 w - - 0 1"), Normal, seed).move == move("c3d5"));
    EXPECT_TRUE(!(think(fen("4k3/2p5/3p4/8/8/8/8/3QK3 w - - 0 1"), Normal, seed).move == move("d1d6")));
    // Qb6 and similar moves would be stalemate.
    const Position win = fen("k7/8/8/2Q5/8/8/8/4K3 w - - 0 1");
    for (Level level : {Easy, Normal, Hard}) {
      Position p = win;
      Undo undo;
      p.make(think(p, level, seed).move, undo);
      EXPECT_TRUE(hasLegalMove(p) || p.inCheck());
    }
  }
}

static uint64_t hashAfter(Position p, const Move &m) {
  Undo undo;
  p.make(m, undo);
  return p.hash();
}

static void testDraws() {
  SearchHooks hooks;
  hooks.nodeLimit = 30000;
  auto request = std::make_unique<SearchRequest>();
  request->historyCount = 2;
  request->history[0] = 1;
  // Winning: the best move is refused once it would repeat an earlier position.
  request->position = fen("4k3/8/8/8/8/8/3Q4/4K3 w - - 10 40");
  request->history[1] = 2;
  const Move best = engine->run(*request, hooks).move;
  request->history[1] = hashAfter(request->position, best);
  const SearchResult other = engine->run(*request, hooks);
  EXPECT_TRUE(!(other.move == best) && other.score > 500);
  // Losing: the repetition is welcome.
  request->position = fen("4k3/3q4/8/8/8/8/P7/4K3 w - - 10 40");
  request->history[1] = hashAfter(request->position, move("e1f1"));
  EXPECT_TRUE(engine->run(*request, hooks).move == move("e1f1"));

  // Only a pawn move avoids the 50 move draw, and taking the last pawn gives the win away.
  EXPECT_TRUE(think(fen("4k3/8/8/8/8/8/P2Q4/4K3 w - - 99 80"), Normal).move.from == at("a2"));
  EXPECT_TRUE(!(think(fen("4k3/8/8/8/1p6/3N4/8/4K3 w - - 0 1"), Normal).move == move("d3b4")));
}

static void testEasySlips() {
  // A free pawn. Easy leaves it now and then, Normal never does.
  const Position p = fen("4k3/pp6/8/3p4/8/2N5/PP6/4K3 w - - 0 1");
  int missed = 0;
  for (uint32_t seed = 1; seed <= 200; ++seed) {
    missed += !(think(p, Easy, seed * 7919).move == move("c3d5"));
    if (seed <= 20) EXPECT_TRUE(think(p, Normal, seed).move == move("c3d5"));
  }
  EXPECT_TRUE(missed > 30 && missed < 90);
  // A queen is too much to overlook.
  for (uint32_t seed = 1; seed <= 100; ++seed)
    EXPECT_TRUE(think(fen("4k3/pp6/8/3q4/8/2N5/PP6/4K3 w - - 0 1"), Easy, seed * 7919).move == move("c3d5"));
}

static void testVeryEasy() {
  // Usually overlooks a mate in one and a free rook, but never a free queen.
  int mates = 0, rooks = 0;
  for (uint32_t seed = 1; seed <= 200; ++seed) {
    mates += think(fen("6k1/5ppp/8/8/8/8/8/R6K w - - 0 1"), VeryEasy, seed * 7919).move == move("a1a8");
    rooks += think(fen("4k3/pp6/8/3r4/8/2N5/PP6/4K3 w - - 0 1"), VeryEasy, seed * 7919).move == move("c3d5");
    EXPECT_TRUE(think(fen("4k3/pp6/8/3q4/8/2N5/PP6/4K3 w - - 0 1"), VeryEasy, seed * 7919).move == move("c3d5"));
    EXPECT_TRUE(think(fen("6k1/5ppp/8/8/8/8/8/R6K w - - 0 1"), Easy, seed * 7919).move == move("a1a8"));
  }
  std::cout << "  Very easy finds " << mates << "/200 mates, takes " << rooks << "/200 rooks\n";
  EXPECT_TRUE(mates > 10 && mates < 100);
  EXPECT_TRUE(rooks > 20 && rooks < 180);
}

// Someone who has just learnt the moves: care is how often they look at what can be taken, in percent.
static Move beginnerMove(Position pos, int care, uint32_t &random) {
  static const int worth[] = {0, 1, 3, 3, 5, 9, 0};
  const auto roll = [&](uint32_t n) { random = random * 1103515245 + 12345; return int((random >> 8) % n); };
  Move moves[MAX_MOVES];
  const int count = legalMoves(pos, moves), from = roll(count);
  if (roll(100) >= care) return moves[from];
  Move best;
  int bestScore = -1000;
  for (int i = 0; i < count; ++i) {
    const Move m = moves[(from + i) % count];
    const int own = worth[typeOf(pos.at(m.from))];
    int score = 2 * worth[typeOf(pos.at(m.to))] + (m.promotion == Queen ? 16 : 0) + (pos.attacked(m.from, Black) ? own / 2 : 0);
    Undo undo;
    pos.make(m, undo);
    if (pos.attacked(m.to, Black)) score -= 2 * own;
    if (pos.inCheck() && !hasLegalMove(pos)) score = 1000;
    pos.unmake(m, undo);
    if (score > bestScore) { bestScore = score; best = m; }
  }
  return best;
}

static void testBeginner() {
  const int games = 40;
  auto request = std::make_unique<SearchRequest>();
  int half[2] = {};
  for (Level level : {Easy, VeryEasy}) for (int game = 0; game < games; ++game) {
    Match m;
    m.start(level, 1000 + game * 77);
    uint32_t random = game + 1;
    for (int plies = 0; m.phase() != Phase::Finished && plies < 300; ++plies) {
      if (m.phase() == Phase::Thinking) {
        EXPECT_TRUE(m.request(*request) && m.answer(request->ticket, engine->run(*request, {}).move));
        continue;
      }
      const Move pick = beginnerMove(m.position(), 60, random);
      EXPECT_TRUE(m.select(pick.from) && m.play(pick.to) && (!pick.promotion || m.promote(pick.promotion)));
    }
    half[level == VeryEasy] += m.outcome() == Outcome::Win ? 2 : m.outcome() == Outcome::Loss ? 0 : 1;
  }
  std::cout << "  Beginner vs Easy " << half[0] / 2.0 << "/" << games << ", vs Very easy " << half[1] / 2.0 << "/" << games << "\n";
  EXPECT_TRUE(half[0] < games / 2 && half[1] >= games);
}

static void testTrades() {
  // Bxd4 costs a bishop for a knight and keeps the pressure, so Easy must see the knight is in danger.
  int moved = 0;
  for (uint32_t seed = 1; seed <= 100; ++seed)
    moved += think(fen("3rk3/6b1/8/8/3N4/2P5/8/4K3 w - - 0 1"), Easy, seed * 7919).move.from == at("d4");
  EXPECT_TRUE(moved > 60);
}

static void testStopping() {
  const Position start;
  SearchHooks hooks;
  hooks.millis = [] { return fakeTime; };
  hooks.pause = [] { fakeTime += 100; ++pauses; };
  fakeTime = 0xffffff00u;  // the clock may wrap while thinking
  pauses = 0;
  const SearchResult timed = think(start, Hard, 1, hooks);
  EXPECT_TRUE(timed.move.valid() && timed.depth >= 1);
  EXPECT_EQ(pauses, 25);  // 2.5 s

  hooks.pause = [] { fakeTime += 1; };
  EXPECT_EQ(think(start, Normal, 1, hooks).depth, 3);
  // Nothing to choose from: no time spent on it.
  EXPECT_EQ(think(fen("k7/8/8/8/8/8/1q6/K7 w - - 0 1"), Hard).depth, 1);

  hooks.pause = [] { engine->cancel(nextTicket); };
  EXPECT_TRUE(!think(start, Hard, 1, hooks).move.valid());
  EXPECT_TRUE(!think(start, Easy).move.valid());  // cancelled before it started
  engine->cancel(nextTicket + 1);
  EXPECT_TRUE(!think(start, Easy).move.valid());  // cancelling a later one drops it too
  nextTicket += 2;
  const SearchResult later = think(start, Easy);
  EXPECT_TRUE(later.move.valid() && later.ticket == nextTicket);
  // Tickets may wrap.
  nextTicket = 0x7fffffffu; engine->cancel(nextTicket - 1);
  EXPECT_TRUE(think(start, Easy).move.valid());
  nextTicket = 0xffffffffu; engine->cancel(nextTicket);
  EXPECT_TRUE(!think(start, Easy).move.valid());
  nextTicket = 1;
  EXPECT_TRUE(think(start, Easy).move.valid());
  engine->cancel(0);

  // Out of time before the first move was judged: still a legal move.
  hooks = {};
  hooks.nodeLimit = 1;
  EXPECT_TRUE(think(start, Hard, 1, hooks).move.valid());
  EXPECT_TRUE(!think(fen("7k/5Q2/6K1/8/8/8/8/8 b - - 0 1"), Hard).move.valid());
}

// Plays whole games through Match for one side and the engine alone for the other.
// Returns half points for `strong`.
static int duel(Level strong, Level weak, uint32_t nodeLimit, int games) {
  int half = 0;
  SearchHooks hooks;
  hooks.nodeLimit = nodeLimit;
  auto request = std::make_unique<SearchRequest>();
  auto match = std::make_unique<Match>();
  for (int game = 0; game < games; ++game) {
    const bool strongIsPlayer = game & 1;
    match->start(strongIsPlayer ? weak : strong, 77 + game);
    int plies = 0;
    for (; match->phase() != Phase::Finished && plies < 300; ++plies) {
      if (match->phase() == Phase::Thinking) {
        EXPECT_TRUE(match->request(*request));
        const Move m = engine->run(*request, hooks).move;
        if (!match->answer(match->ticket(), m)) { failures++; std::cerr << "FAIL illegal engine move\n"; return -1; }
        continue;
      }
      request->position = match->position();
      request->historyCount = 0;
      request->level = strongIsPlayer ? strong : weak;
      request->seed = game * 1000 + plies + 1;
      const Move m = engine->run(*request, hooks).move;
      bool ok = match->select(m.from) && match->play(m.to);
      if (ok && m.promotion) ok = match->promote(m.promotion);
      if (!ok) { failures++; std::cerr << "FAIL illegal player move\n"; return -1; }
    }
    if (match->outcome() == Outcome::Win) half += strongIsPlayer ? 2 : 0;
    else if (match->outcome() == Outcome::Loss) half += strongIsPlayer ? 0 : 2;
    else half += 1;
  }
  return half;
}

static void testLevels() {
  const int games = 12;
  const int normal = duel(Normal, Easy, 20000, games), hard = duel(Hard, Normal, 20000, games);
  std::cout << "  Normal vs Easy " << normal / 2.0 << "/" << games << ", Hard vs Normal " << hard / 2.0 << "/" << games << "\n";
  EXPECT_TRUE(normal >= games * 2 * 3 / 4);
  EXPECT_TRUE(hard >= games * 2 * 3 / 5);
}

// --- Game flow ---

static bool step(Match &m, const char *text) {
  const Move wanted = move(text);
  if (m.phase() == Phase::Thinking) return m.answer(m.ticket(), wanted);
  return m.select(wanted.from) && m.play(wanted.to) && (!wanted.promotion || m.promote(wanted.promotion));
}

static void testMatchInput() {
  Match m;
  EXPECT_TRUE(!m.select(at("e2")));  // not started
  m.start(Normal, 1);
  EXPECT_TRUE(!m.select(at("e4")) && !m.select(at("e7")) && !m.select(at("a1")));
  EXPECT_TRUE(!m.play(at("e4")));
  EXPECT_TRUE(m.select(at("e2")) && m.canReach(at("e4")) && !m.canReach(at("e5")));
  EXPECT_TRUE(!m.play(at("e5")) && m.selected() == at("e2"));
  m.deselect();
  EXPECT_TRUE(!m.canReach(at("e4")));
  EXPECT_TRUE(step(m, "e2e4") && m.phase() == Phase::Thinking && !m.select(at("d2")));

  auto request = std::make_unique<SearchRequest>();
  EXPECT_TRUE(m.request(*request));
  const uint32_t dropped = request->ticket;
  EXPECT_TRUE(m.request(*request) && !m.answer(dropped, move("e7e5")));  // asked again, the first answer is void
  const uint32_t ticket = m.ticket();
  EXPECT_EQ(request->ticket, ticket);
  EXPECT_TRUE( request->position.hash() == m.position().hash() && request->historyCount == 0);
  EXPECT_TRUE(!m.answer(ticket, move("e7e4")) && !m.answer(ticket, Move{}) && !m.answer(ticket - 1, move("e7e5")));
  m.start(Normal, 2);
  step(m, "d2d4");
  EXPECT_TRUE(!m.answer(ticket, move("e7e5")));  // answer of the game before
  // Two games in separate objects, played alike: the first answer must not fit the second game.
  Match one, two;
  for (Match *game : {&one, &two}) { game->start(Normal, 1); step(*game, "e2e4"); game->request(*request); }
  EXPECT_TRUE(!two.answer(one.ticket(), move("e7e5")) && two.answer(two.ticket(), move("e7e5")));
  EXPECT_TRUE(m.resign() && !m.resign() && m.ending() == Ending::Resigned && m.outcome() == Outcome::Loss);
}

static void testPromotion() {
  Match m;
  EXPECT_TRUE(m.restore("7k/P7/8/8/8/8/8/4K3 w - - 0 1", Easy, 1));
  EXPECT_TRUE(m.select(at("a7")) && m.play(at("a8")) && m.phase() == Phase::Promotion && m.promotionSquare() == at("a8"));
  EXPECT_TRUE(!m.promote(King) && !m.promote(Pawn) && !m.select(at("e1")));
  EXPECT_TRUE(m.cancelPromotion() && m.phase() == Phase::PlayerTurn && m.position().at(at("a7")) == piece(White, Pawn));
  EXPECT_TRUE(step(m, "a7a8r") && m.position().at(at("a8")) == piece(White, Rook) && m.check());
}

static void testEndings() {
  const auto ends = [](const char *start, const char *text, Ending why, Outcome who) {
    Match m;
    EXPECT_TRUE(m.restore(start, Normal, 1) && step(m, text));
    EXPECT_TRUE(m.phase() == Phase::Finished && m.ending() == why && m.outcome() == who);
    EXPECT_TRUE(!m.resign());
  };
  ends("6k1/5ppp/8/8/8/8/8/R5K1 w - - 0 1", "a1a8", Ending::Checkmate, Outcome::Win);
  ends("r5k1/8/8/8/8/8/5PPP/6K1 b - - 0 1", "a8a1", Ending::Checkmate, Outcome::Loss);
  ends("7k/8/6K1/8/8/8/8/5Q2 w - - 0 1", "f1f7", Ending::Stalemate, Outcome::Draw);
  ends("4k3/8/8/8/8/8/4p3/4K3 w - - 0 1", "e1e2", Ending::Material, Outcome::Draw);
  ends("4k3/8/8/8/8/8/8/R3K3 w - - 99 80", "a1a2", Ending::FiftyMoves, Outcome::Draw);
  ends("6k1/5ppp/8/8/8/8/8/R5K1 w - - 99 80", "a1a8", Ending::Checkmate, Outcome::Win);

  Match m;
  m.start(Normal, 1);
  const char *dance[] = {"g1f3", "g8f6", "f3g1", "f6g8"};
  for (int i = 0; i < 8; ++i) {
    EXPECT_TRUE(m.phase() != Phase::Finished);
    EXPECT_TRUE(step(m, dance[i % 4]));
    auto request = std::make_unique<SearchRequest>();
    if (m.request(*request)) {
      EXPECT_EQ(request->historyCount, i + 1);
      EXPECT_EQ(request->history[0], Position().hash());
    }
  }
  EXPECT_TRUE(m.ending() == Ending::Repetition && m.outcome() == Outcome::Draw);

  // The first time round e.p. was possible, so that position was a different one.
  EXPECT_TRUE(m.restore("4k3/3p4/8/4P3/8/8/8/R3K3 b - - 0 1", Normal, 1) && step(m, "d7d5"));
  const char *walk[] = {"a1a2", "e8e7", "a2a1", "e7e8"};
  for (int i = 0; i < 9; ++i) {  // counting that position too would end it after eight
    EXPECT_TRUE(m.phase() != Phase::Finished);
    EXPECT_TRUE(step(m, walk[i % 4]));
  }
  EXPECT_TRUE(m.ending() == Ending::Repetition);
}

int main() {
  testMoveCounts();
  testHash();
  testSpecialMoves();
  testMaterialAndFen();
  testEvaluation();
  testMates();
  testJudgement();
  testDraws();
  testEasySlips();
  testVeryEasy();
  testBeginner();
  testTrades();
  testStopping();
  testMatchInput();
  testPromotion();
  testEndings();
  testLevels();
  std::cout << "chess tests: " << (failures ? "FAILED" : "OK") << "\n";
  return failures ? 1 : 0;
}
