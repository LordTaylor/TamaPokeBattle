#include "chess_match.h"
#include <string.h>

namespace chess {
uint32_t Match::lastTicket = 0;

void Match::start(Level level, uint32_t seed) {
  pos.reset();
  mine = White;
  human = false;
  begin(level, seed);
}

void Match::startVersus(Color player) {
  pos.reset();
  mine = player;
  human = true;
  begin(Normal, 1);
}

bool Match::restore(const char *fen, Level level, uint32_t seed) {
  Position from;
  if (!from.fromFen(fen)) return false;
  pos = from;
  mine = White;
  human = false;
  begin(level, seed);
  return true;
}

void Match::begin(Level level, uint32_t seed) {
  strength = level;
  random = seed;
  end = Ending::None;
  result = Outcome::None;
  last = Move{};
  played = 0;
  moves = 0;
  remember();
  nextTurn();
}

void Match::remember() {
  if (!pos.quietPlies() || played == HISTORY_MAX) played = 0;
  searchKeys[played] = pos.hash();
  drawKeys[played++] = pos.repetitionKey();
}

bool Match::threefold() const {
  int seen = 0;
  for (int i = 0; i < played; ++i) seen += drawKeys[i] == drawKeys[played - 1];
  return seen >= 3;
}

void Match::nextTurn() {
  number = ++lastTicket;
  picked = pending = NO_SQUARE;
  legalCount = legalMoves(pos, legal);
  const bool playerMoves = pos.side() == mine;
  // Mate comes first: it wins even on the move that would complete a draw.
  if (!legalCount) {
    if (pos.inCheck()) finish(Ending::Checkmate, playerMoves ? Outcome::Loss : Outcome::Win);
    else finish(Ending::Stalemate, Outcome::Draw);
  } else if (pos.insufficientMaterial()) finish(Ending::Material, Outcome::Draw);
  else if (threefold()) finish(Ending::Repetition, Outcome::Draw);
  else if (pos.quietPlies() >= 100) finish(Ending::FiftyMoves, Outcome::Draw);
  else state = playerMoves ? Phase::PlayerTurn : Phase::Thinking;
}

void Match::finish(Ending why, Outcome who) {
  state = Phase::Finished;
  end = why;
  result = who;
}

void Match::commit(const Move &m) {
  Undo undo;
  pos.make(m, undo);
  last = m;
  ++moves;
  random += 0x9e3779b9u;
  remember();
  nextTurn();
}

const Move *Match::findLegal(const Move &m) const {
  for (int i = 0; i < legalCount; ++i) if (legal[i] == m) return &legal[i];
  return nullptr;
}

bool Match::select(Square s) {
  if (state != Phase::PlayerTurn) return false;
  for (int i = 0; i < legalCount; ++i) if (legal[i].from == s) { picked = s; return true; }
  return false;
}

void Match::deselect() {
  if (state == Phase::PlayerTurn) picked = NO_SQUARE;
}

bool Match::canReach(Square to) const {
  if (state != Phase::PlayerTurn || picked == NO_SQUARE) return false;
  for (int i = 0; i < legalCount; ++i) if (legal[i].from == picked && legal[i].to == to) return true;
  return false;
}

bool Match::play(Square to) {
  if (!canReach(to)) return false;
  const Move plain{picked, to, NoPiece};
  if (findLegal(plain)) commit(plain);
  else {
    pending = to;
    state = Phase::Promotion;
  }
  return true;
}

bool Match::promote(PieceType type) {
  if (state != Phase::Promotion) return false;
  const Move m{picked, pending, type};
  if (!findLegal(m)) return false;
  commit(m);
  return true;
}

bool Match::cancelPromotion() {
  if (state != Phase::Promotion) return false;
  state = Phase::PlayerTurn;
  picked = pending = NO_SQUARE;
  return true;
}

bool Match::resign() {
  if (state == Phase::Finished) return false;
  resignFor(Outcome::Loss);
  return true;
}

bool Match::opponentResigned() {
  if (!human || state == Phase::Finished) return false;
  resignFor(Outcome::Win);
  return true;
}

void Match::resignFor(Outcome who) {
  number = ++lastTicket;  // an answer still on its way is now void
  picked = pending = NO_SQUARE;
  finish(Ending::Resigned, who);
}

bool Match::opponentMove(const Move &m, uint32_t board) {
  if (!human || state != Phase::Thinking || !findLegal(m)) return false;
  Position after = pos;
  Undo undo;
  after.make(m, undo);
  if (uint32_t(after.hash()) != board) return false;
  commit(m);
  return true;
}

bool Match::request(SearchRequest &out) {
  if (human || state != Phase::Thinking) return false;
  out.position = pos;
  out.historyCount = uint8_t(played - 1);  // the engine adds the current position itself
  memcpy(out.history, searchKeys, out.historyCount * sizeof searchKeys[0]);
  out.level = strength;
  out.seed = random;
  out.ticket = number = ++lastTicket;  // asking again works after a cancel
  return true;
}

bool Match::answer(uint32_t ticketOfAnswer, const Move &m) {
  if (human || state != Phase::Thinking || ticketOfAnswer != number || !findLegal(m)) return false;
  commit(m);
  return true;
}
}
