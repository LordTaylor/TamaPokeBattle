#pragma once
#include "chess_link.h"
#include "chess_ui.h"
#include "pocket_pages.h"

// Finding the second player: search, comparing codes, and why a game was called off.
namespace chessui {
// The chess menu: the levels from the easiest, then the second player.
constexpr chess::Level MENU_LEVELS[] = {chess::VeryEasy, chess::Easy, chess::Normal, chess::Hard};
constexpr int TWO_PLAYERS = 4, MENU_ROWS = 5;
constexpr Rect menuRow(int i) { return {73, 109 + 56 * i, 320, 52}; }
inline int menuHit(int x, int y) {
  for (int i = 0; i < MENU_ROWS; ++i) if (menuRow(i).hit(x, y)) return i;
  return -1;
}
inline void drawMenu(View v) {
  static const WorldText names[MENU_ROWS] = {W_VERY_EASY, W_EASY, W_NORMAL, W_HARD, W_TWO_PLAYERS};
  static const uint16_t colors[MENU_ROWS] = {cream, mint, gold, 0xfbca, ice};
  v.scene(false);
  v.panel({110, 39, 246, 62}, 22, ink);
  v.label(233, 57, 208, 19, W(W_CHESS), gold);
  v.label(233, 83, 225, 22, W(W_DIFFICULTY), cream);
  for (int i = 0; i < MENU_ROWS; ++i) {
    const Rect r = menuRow(i);
    v.panel(r, 22, ink);
    v.panel({r.x + 4, r.y + 4, r.w - 8, r.h - 8}, 18, colors[i]);
    v.label(233, r.cy(), 280, 23, W(names[i]), ink);
  }
  v.button(training::exitButton, backText(), ice, 18);
}

inline bool canAccept(const ChessLink &link) { return link.state() == ChessLink::Offer && link.partnerSpecies() > 0; }
inline const char *tableText(ChessLink::State s) {
  switch (s) {
    case ChessLink::Search: return W(W_SEARCHING);
    case ChessLink::Offer: return W(W_COMPARE);
    case ChessLink::Ready: return W(W_WAITING);
    case ChessLink::Lost: return W(W_LOST);
    case ChessLink::Update: return W(W_UPDATE);
    default: return W(W_CANCELLED);
  }
}
// portrait(species, x, y, size)
template <class Portrait> void drawTable(View v, const ChessLink &link, Portrait portrait) {
  v.scene(false, true);
  pages::heading(v, W(W_CHESS));
  if (link.paired()) {
    char s[48];
    snprintf(s, sizeof s, W(W_CODE_FMT), link.code());
    v.label(233, 91, 300, 24, s, gold);
    for (int i = 0; i < 2; ++i) {
      const int x = i ? 322 : 144;
      const int16_t species = i ? link.partnerSpecies() : link.species();
      const char *name = i ? link.partner() : link.trainer();
      const chess::Color color = i ? chess::other(link.color()) : link.color();
      v.panel({x - 78, 112, 156, 160}, 20, cream);
      v.label(x, 132, 140, 17, *name ? name : "?", track);
      if (species) portrait(species, x, 180, 70);
      v.panel({x - 24, 219, 48, 48}, 12, darkCell);
      drawPiece(v, chess::piece(color, chess::King), x, 243);
    }
  } else {
    drawPiece(v, chess::piece(chess::White, chess::King), 193, 175, 2 * PIECE_SIZE);
    drawPiece(v, chess::piece(chess::Black, chess::King), 273, 175, 2 * PIECE_SIZE);
    v.label(233, 258, 340, 18, W(W_BOTH_PICK));
  }
  v.label(233, 302, 340, 21, tableText(link.state()), gold);
  if (canAccept(link)) v.button(balls::accept, W(W_READY), mint);
  v.button(balls::cancel, link.active() ? backText() : "OK", ice);
}
}
