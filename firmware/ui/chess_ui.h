#pragma once
#include "chess_game.h"
#include "chess_pieces.h"

namespace chessui {
using namespace pocket;
constexpr uint16_t lightCell = rgb(236,224,196), darkCell = rgb(112,150,138);
constexpr uint16_t lastLight = rgb(247,224,120), lastDark = rgb(178,178,84);
constexpr uint16_t danger = rgb(238,92,80), pieceDark = rgb(30,38,52), pieceLight = cream;

inline uint16_t blend(uint16_t under, uint16_t over, int amount) {  // amount 0-15
  if (!amount) return under;
  if (amount == 15) return over;
  const int r = (under >> 11) * (15 - amount) + (over >> 11) * amount;
  const int g = ((under >> 5) & 63) * (15 - amount) + ((over >> 5) & 63) * amount;
  const int b = (under & 31) * (15 - amount) + (over & 31) * amount;
  return uint16_t((r / 15) << 11 | (g / 15) << 5 | (b / 15));
}
inline void drawPiece(View v, chess::Piece p, int cx, int cy, int size = PIECE_SIZE) {
  if (!p) return;
  const bool white = chess::colorOf(p) == chess::White;
  const uint8_t *mask = pieceMask[(white ? 0 : 6) + chess::typeOf(p) - 1];
  const uint16_t body = white ? pieceLight : pieceDark, line = white ? ink : lightCell;
  const int left = cx - size / 2, top = cy - size / 2;
  for (int y = 0; y < size; ++y) for (int x = 0; x < size; ++x) {
    if ((unsigned)(left + x) >= 466 || (unsigned)(top + y) >= 466) continue;
    const uint8_t m = mask[y * PIECE_SIZE / size * PIECE_SIZE + x * PIECE_SIZE / size];
    if (!m) continue;
    uint16_t &pixel = v.fb[(top + y) * 466 + left + x];
    pixel = blend(blend(pixel, body, m >> 4), line, m & 15);
  }
}
inline void frame(View v, Rect r, int width, uint16_t color) {
  v.panel({r.x, r.y, r.w, width}, 0, color);
  v.panel({r.x, r.y + r.h - width, r.w, width}, 0, color);
  v.panel({r.x, r.y, width, r.h}, 0, color);
  v.panel({r.x + r.w - width, r.y, width, r.h}, 0, color);
}
inline void drawBoard(View v, const Game &game) {
  const chess::Match &match = game.match;
  const chess::Position &pos = match.position();
  const chess::Move last = match.lastMove();
  v.panel({board.x - 4, board.y - 4, board.w + 8, board.h + 8}, 4, track);
  for (int rank = 0; rank < 8; ++rank) for (int file = 0; file < 8; ++file) {
    const chess::Square s = chess::square(file, rank);
    const Rect r = cell(s, match.player());
    const chess::Piece p = pos.at(s);
    const bool light = (file + rank) & 1;
    uint16_t color = light ? lightCell : darkCell;
    if (last.valid() && (s == last.from || s == last.to)) color = light ? lastLight : lastDark;
    if (s == match.selected()) color = gold;
    if (match.check() && s == pos.king(pos.side())) color = danger;
    v.panel(r, 0, color);
    const bool target = match.canReach(s);
    if (target && p) frame(v, r, 4, mint);
    drawPiece(v, p, r.cx(), r.cy());
    if (target && !p) {
      v.oval(r.cx(), r.cy(), 8, 8, ink);
      v.oval(r.cx(), r.cy(), 6, 6, mint);
    }
    if (target && s == game.hover()) {
      frame(v, r, 4, ink);
      frame(v, {r.x + 1, r.y + 1, r.w - 2, r.h - 2}, 2, cream);
    }
  }
}
inline const char *backText() { return gLang == LANG_PL ? "Wróć" : T(S_BACK); }
inline const char *endingText(chess::Ending e) {
  switch (e) {
    case chess::Ending::Checkmate: return W(W_MATE);
    case chess::Ending::Stalemate: return W(W_STALEMATE);
    case chess::Ending::Repetition: return W(W_REPEATED);
    case chess::Ending::FiftyMoves: return W(W_FIFTY_MOVES);
    case chess::Ending::Material: return W(W_FEW_PIECES);
    case chess::Ending::Resigned: return W(W_GAVE_UP);
    default: return "";
  }
}
inline const char *outcomeText(chess::Outcome o) {
  return W(o == chess::Outcome::Win ? W_CHESS_WON : o == chess::Outcome::Draw ? W_CHESS_DRAW : W_CHESS_LOST);
}
inline void drawPlay(View v, const Game &game) {
  const chess::Match &match = game.match;
  const bool over = match.phase() == chess::Phase::Finished;
  v.panel({0, 0, 466, 466}, 0, ink);
  const char *status = over ? endingText(match.ending()) :
    match.phase() == chess::Phase::Promotion ? W(W_PROMOTE) :
    game.partnerSilent() ? W(W_SEARCHING) :
    game.othersTurn() ? W(match.versus() ? W_THEIR_MOVE : W_THINKING) : match.check() ? W(W_CHECK) : W(W_YOUR_MOVE);
  v.label(233, 45, 262, 23, status, over || match.check() ? gold : cream);
  drawBoard(v, game);
  if (match.phase() == chess::Phase::Promotion) {
    v.panel({65, 181, 336, 108}, 20, ink);
    for (int i = 0; i < 4; ++i) {
      const Rect r = promotion(i);
      v.button(r, "", mint);
      drawPiece(v, chess::piece(match.player(), PROMOTIONS[i]), r.cx(), r.cy(), 2 * PIECE_SIZE - 8);
    }
  }
  if (game.leaving()) {
    v.panel({63, 152, 340, 164}, 23, ink);
    v.label(233, 186, 310, 21, W(W_LEAVE_CHESS));
    v.label(233, 219, 300, 17, W(game.leavingLoses() ? W_LEAVER_LOSES : W_NOT_SAVED), gold);
    v.button(leaveYes, T(S_YES), gold);
    v.button(leaveNo, T(S_NO), mint);
  } else v.button(lowButton, over ? W(W_CONTINUE) : backText(), over ? gold : ice, 18);
}
// actor(x, ground, size, direction) draws the player's companion.
template <class Actor> void drawSummary(View v, const Game &game, Actor actor, int defence, int joy) {
  const chess::Match &match = game.match;
  const bool won = match.outcome() == chess::Outcome::Win;
  char t[48];
  v.scene(false);
  v.panel({91, 46, 284, 50}, 19, ink);
  v.label(233, 71, 255, 25, outcomeText(match.outcome()), gold);
  v.oval(226, 211, 85, 11, 0x352d);
  actor(213, 211, 92, 0);
  drawPiece(v, chess::piece(won ? match.player() : chess::other(match.player()), chess::King), 300, 178, 2 * PIECE_SIZE);
  v.panel({28, 230, 410, 97}, 24, ink);
  v.label(233, 252, 376, 21, endingText(match.ending()), cream);
  snprintf(t, sizeof t, "%s +%d", W(W_FUN), joy);
  v.label(233, won ? 280 : 292, 346, 19, t, mint);
  if (won) {
    snprintf(t, sizeof t, T(S_DEF_GAIN_FMT), defence);
    v.label(233, 306, 340, 19, t, mint);
  }
  v.button(training::beginButton, W(W_RETRY_GAME), gold, 23);
  v.button(training::exitButton, backText(), ice, 18);
}
}
