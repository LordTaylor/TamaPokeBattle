#pragma once
#include "backup_card.h"
#include "ball_picker.h"
#include "pocket_pages.h"

// Kopie na karcie: lista, a po wybraniu jednej podsumowanie i przycisk do przytrzymania.
namespace card_copies {
using namespace pocket;
constexpr Rect row(int i) { return {59, 88 + i * 74, 348, 66}; }

inline void name(char *out, size_t n, const BackupCard::Copy &c) {
  snprintf(out, n, "%s", *c.nick ? c.nick : c.species < 1 ? T(S_EGG_HDR) : dexName(c.species));
}
inline void age(char *out, size_t n, const BackupCard::Copy &c, uint32_t now) {
  const uint32_t days = now / BackupCard::DAY >= c.created / BackupCard::DAY ? now / BackupCard::DAY - c.created / BackupCard::DAY : 0;
  if (days) snprintf(out, n, T(S_COPY_DAYS_FMT), (unsigned)days);
  else snprintf(out, n, "%s", T(S_COPY_TODAY));
}
inline void list(View &v, const BackupCard &card, uint32_t now, StrId note) {
  v.scene(false, true);
  pages::heading(v, T(S_COPY_TITLE));
  bool any = false;
  for (int i = 0; i < BackupCard::SLOTS; i++) {
    const auto &c = card.copy(i);
    if (!c.valid) continue;
    any = true;
    char who[24], when[24], line[52];
    name(who, sizeof(who), c);
    age(when, sizeof(when), c, now);
    snprintf(line, sizeof(line), "%s  -  %s", who, when);
    v.panel(row(i), 16, cream);
    v.label(233, row(i).y + 22, 320, 20, line, ink);
    snprintf(line, sizeof(line), "%s %u   %s %u", T(S_TEAM), c.team, T(S_PBX_TITLE), c.box);
    v.label(233, row(i).y + 47, 320, 16, line, track);
  }
  if (!any) v.label(233, 220, 340, 22, T(note == STR_COUNT ? S_COPY_NONE : note), cream);
  pages::nav(v, false, false);
}
inline void detail(View &v, const BackupCard::Copy &c, uint32_t now, int percent, StrId note) {
  v.scene(false, true);
  pages::heading(v, T(S_COPY_TITLE));
  char text[52];
  name(text, sizeof(text), c);
  v.label(233, 125, 340, 32, text, gold);
  age(text, sizeof(text), c, now);
  v.label(233, 170, 340, 20, text, cream);
  snprintf(text, sizeof(text), "%s %u   %s %u", T(S_TEAM), c.team, T(S_PBX_TITLE), c.box);
  v.label(233, 208, 360, 20, text, cream);
  v.panel({53, 240, 360, 80}, 18, ink);
  v.label(233, 264, 335, 18, T(note == STR_COUNT ? S_COPY_REPLACES : note), note == STR_COUNT ? cream : gold);
  v.label(233, 296, 335, 16, T(S_COPY_UNDO_HINT), ice);
  balls::holdButton(v, balls::accept, T(S_HOLD), percent);
  v.button(balls::cancel, T(S_NO), mint);
}
}  // namespace card_copies
