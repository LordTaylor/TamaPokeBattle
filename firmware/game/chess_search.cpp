#include "chess_search.h"
#include "chess_eval.h"
#include <string.h>

namespace chess {
namespace {
struct Strength {
  uint8_t depth;
  uint16_t millis;
  uint8_t slipPercent;  // how often a weaker move is played on purpose
  uint16_t slipMargin;  // and how much worse it may be, in centipawns
  bool missesMate;      // a slip may even overlook a mate in one
};
constexpr Strength STRENGTH[] = {
  {1, 1000, 35, 250, false},
  {3, 1500, 0, 0, false},
  {20, 2500, 0, 0, false},
  {1, 1000, 85, 700, true},
};
constexpr int INFINITE = 32000;
constexpr int JITTER = 8;  // keeps equal games from repeating move for move
constexpr int EVEN_TRADE = 50;  // a bishop for a knight is no loss
constexpr uint32_t POLL_MASK = 255;

constexpr bool isMate(int score) { return score > MATE_BOUND || score < -MATE_BOUND; }
}

uint32_t Search::roll(uint32_t n) {
  random ^= random << 13;
  random ^= random >> 17;
  random ^= random << 5;
  return random % n;
}

bool Search::outOfTime() {
  if (expired) return true;
  if ((++nodes & POLL_MASK) == 0) {
    if (hooks.pause) hooks.pause();
    if (hooks.millis && hooks.millis() - startedAt >= timeLimit) expired = true;
  }
  if (dropped() || (hooks.nodeLimit && nodes >= hooks.nodeLimit)) expired = true;
  return expired;
}

// Coming back to an earlier position once is enough to call it a draw while searching.
bool Search::repeated() const {
  const int oldest = keyCount - 1 - position.quietPlies();
  for (int i = keyCount - 3; i >= 0 && i >= oldest; i -= 2) if (keys[i] == keys[keyCount - 1]) return true;
  return false;
}

void Search::rank(int first, int count, int ply) {
  for (int i = first; i < first + count; ++i) {
    const Move &m = arena[i];
    const PieceType mover = typeOf(position.at(m.from));
    if (position.isCapture(m) || m.promotion) {
      const PieceType victim = position.at(m.to) ? typeOf(position.at(m.to)) : position.isCapture(m) ? Pawn : NoPiece;
      order[i] = 1000000 + (PIECE_VALUE[victim] + PIECE_VALUE[m.promotion]) * 16 - mover;
    } else if (m == killers[ply][0]) order[i] = 900000;
    else if (m == killers[ply][1]) order[i] = 800000;
    else order[i] = quietScore[position.at(m.from)][index64(m.to)];
  }
}

void Search::pickBest(int from, int end) {
  int best = from;
  for (int i = from + 1; i < end; ++i) if (order[i] > order[best]) best = i;
  const Move move = arena[from];
  const int32_t value = order[from];
  arena[from] = arena[best]; order[from] = order[best];
  arena[best] = move; order[best] = value;
}

Search::AfterMove Search::afterMove(const Move &m) {
  Undo undo;
  position.make(m, undo);
  const AfterMove after = hasLegalMove(position) ? GoesOn : position.inCheck() ? Mated : Stuck;
  position.unmake(m, undo);
  return after;
}

// Score of a legal move for the side playing it.
int Search::child(const Move &m, int depth, int alpha, int beta, int ply) {
  Undo undo;
  position.make(m, undo);
  keys[keyCount++] = position.hash();
  const int score = -negamax(depth, -beta, -alpha, ply + 1, false);
  --keyCount;
  position.unmake(m, undo);
  return score;
}

// Captures not worth following: too small to matter, or a big piece for a guarded smaller one.
bool Search::hopeless(const Move &m, int standing, int alpha) const {
  if (m.promotion) return m.promotion != Queen;
  const PieceType target = typeOf(position.at(m.to));
  const int gain = PIECE_VALUE[target ? target : Pawn];
  if (standing + gain + 200 <= alpha) return true;
  const PieceType mover = typeOf(position.at(m.from));
  return mover != King && PIECE_VALUE[mover] > gain + EVEN_TRADE && position.attacked(m.to, other(position.side()));
}

int Search::quiesce(int alpha, int beta, int ply) {
  if (outOfTime()) return 0;
  const int standing = evaluate(position);
  if (standing >= beta || ply >= MAX_PLY || arenaUsed + MAX_MOVES > ARENA) return standing;
  if (standing > alpha) alpha = standing;
  int best = standing;
  const int first = arenaUsed;
  const int count = pseudoMoves(position, arena + first, true);
  arenaUsed += count;
  rank(first, count, 0);
  for (int i = first; i < first + count; ++i) {
    pickBest(i, first + count);
    const Move m = arena[i];
    if (hopeless(m, standing, alpha)) continue;
    Undo undo;
    position.make(m, undo);
    if (position.attacked(position.king(other(position.side())), position.side())) {
      position.unmake(m, undo);
      continue;
    }
    const int score = -quiesce(-beta, -alpha, ply + 1);
    position.unmake(m, undo);
    if (expired) break;
    if (score > best) best = score;
    if (score > alpha) alpha = score;
    if (alpha >= beta) break;
  }
  arenaUsed = first;
  return best;
}

int Search::negamax(int depth, int alpha, int beta, int ply, bool afterNull) {
  if (repeated() || position.insufficientMaterial()) return 0;
  const bool check = position.inCheck();
  if (position.quietPlies() >= 100) return check && !hasLegalMove(position) ? ply - MATE : 0;
  if (check) ++depth;  // never stop in the middle of a check, that is how mates are seen
  if (depth <= 0) return quiesce(alpha, beta, ply);
  if (outOfTime()) return 0;
  if (ply >= MAX_PLY - 1 || arenaUsed + MAX_MOVES > ARENA) return evaluate(position);

  // If passing the turn still holds beta, a real move will too. Unsafe with pawns only (zugzwang).
  if (!check && !afterNull && depth >= 3 && !isMate(beta) && evaluate(position) >= beta) {
    bool officer = false;
    for (int s = 0; s < 128 && !officer; ++s) {
      if (!onBoard(s)) { s += 7; continue; }
      const Piece at = position.at(Square(s));
      officer = at && colorOf(at) == position.side() && typeOf(at) != Pawn && typeOf(at) != King;
    }
    if (officer) {
      Undo undo;
      position.makeNull(undo);
      keys[keyCount++] = position.hash();
      const int score = -negamax(depth - 3, -beta, -beta + 1, ply + 1, true);
      --keyCount;
      position.unmakeNull(undo);
      if (expired) return 0;
      if (score >= beta) return isMate(score) ? beta : score;
    }
  }

  const int first = arenaUsed;
  const int count = pseudoMoves(position, arena + first);
  arenaUsed += count;
  rank(first, count, ply);
  int best = -INFINITE;
  int tried = 0;
  for (int i = first; i < first + count; ++i) {
    pickBest(i, first + count);
    const Move m = arena[i];
    if (!position.leavesKingSafe(m)) continue;
    const bool quiet = !position.isCapture(m) && !m.promotion;
    int score;
    if (!tried++) score = child(m, depth - 1, alpha, beta, ply);
    else {
      // Later moves only have to prove they are worse, and unlikely ones may do so at less depth.
      const int less = quiet && !check && depth >= 3 && tried > 4 && order[i] < 800000 ? (tried > 12 ? 2 : 1) : 0;
      score = child(m, depth - 1 - less, alpha, alpha + 1, ply);
      if (less && score > alpha && !expired) score = child(m, depth - 1, alpha, alpha + 1, ply);
      if (score > alpha && score < beta && !expired) score = child(m, depth - 1, alpha, beta, ply);
    }
    if (expired) break;
    if (score > best) best = score;
    if (score > alpha) alpha = score;
    if (alpha < beta) continue;
    if (quiet) {
      if (!(m == killers[ply][0])) {
        killers[ply][1] = killers[ply][0];
        killers[ply][0] = m;
      }
      uint16_t &value = quietScore[position.at(m.from)][index64(m.to)];
      value = value + depth * depth > 60000 ? 60000 : value + depth * depth;
    }
    break;
  }
  arenaUsed = first;
  if (expired) return 0;
  if (!tried) return check ? ply - MATE : 0;
  return best;
}

SearchResult Search::run(const SearchRequest &request, const SearchHooks &with) {
  const Strength &strength = STRENGTH[request.level];
  position = request.position;
  hooks = with;
  ticket = request.ticket;
  expired = false;
  nodes = 0;
  arenaUsed = 0;
  startedAt = hooks.millis ? hooks.millis() : 0;
  timeLimit = strength.millis;
  random = request.seed ? request.seed : 1;
  for (auto &pair : killers) pair[0] = pair[1] = Move{};
  memset(quietScore, 0, sizeof quietScore);
  keyCount = request.historyCount;
  memcpy(keys, request.history, keyCount * sizeof keys[0]);
  keys[keyCount++] = position.hash();

  SearchResult result;
  result.ticket = ticket;
  const int count = legalMoves(position, arena);
  if (!count) return result;
  for (int i = 0; i < count; ++i) {
    // Shuffle while copying, so moves of equal worth take turns.
    const int j = int(roll(i + 1));
    root[i] = root[j];
    root[j] = {arena[i], uint8_t(roll(JITTER)), afterMove(arena[i]), 0};
  }
  const bool slips = strength.slipPercent && roll(100) < strength.slipPercent;
  result.move = root[0].move;
  const int deepest = count == 1 ? 1 : strength.depth;  // nothing to choose

  for (int depth = 1; depth <= deepest; ++depth) {
    int alpha = -INFINITE, best = -1;
    for (int i = 0; i < count; ++i) {
      RootMove &r = root[i];
      // Slipping needs the true score of every move, so nothing may be cut off.
      const int floor = strength.slipPercent || best < 0 ? -INFINITE : alpha - r.jitter;
      int score;
      if (r.after != GoesOn) score = r.after == Mated ? MATE - 1 : 0;
      else {
        const bool probe = floor > -INFINITE;
        score = child(r.move, depth - 1, floor, probe ? floor + 1 : INFINITE, 0);
        if (probe && score > floor && !expired) score = child(r.move, depth - 1, floor, INFINITE, 0);
      }
      if (expired) break;
      if (!isMate(score)) score += r.jitter;
      r.score = score;
      if (best < 0 || score > alpha) { best = i; alpha = score; }
    }
    if (best >= 0) {
      result.move = root[best].move;
      result.score = alpha;
      // Try the best move first at the next depth.
      const RootMove top = root[best];
      for (int i = best; i > 0; --i) root[i] = root[i - 1];
      root[0] = top;
    }
    if (expired) break;
    result.depth = depth;
    if (isMate(alpha)) break;  // deeper search cannot improve on a forced mate
  }
  int top = result.score;
  if (slips && strength.missesMate && top > MATE_BOUND) {
    int other = -INFINITE;
    for (int i = 0; i < count; ++i) if (!isMate(root[i].score) && root[i].score > other) other = root[i].score;
    if (other > -INFINITE) top = other;
  }
  if (slips && !expired && !isMate(top)) {
    int close = 0;
    for (int i = 0; i < count; ++i) if (root[i].score <= top && top - root[i].score <= strength.slipMargin) root[close++] = root[i];
    const RootMove &pick = root[roll(close)];
    result.move = pick.move;
    result.score = pick.score;
  }
  result.nodes = nodes;
  if (dropped()) result.move = Move{};
  return result;
}
}
