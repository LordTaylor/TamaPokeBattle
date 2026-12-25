#pragma once
#include "adventure.h"
#include "ball_picker.h"
#include "pocket_pages.h"
#include "world_text.h"

// Rysowanie ekranow przygody. Bez stanu gry: wszystko dostaje w argumentach.
namespace advui {
using namespace pocket;

constexpr Rect hub[6] = { {63,108,166,76}, {237,108,166,76}, {63,196,166,76}, {237,196,166,76}, {72,284,157,66}, {237,284,157,66} };
constexpr Rect mainButton{93,336,280,50};
constexpr Rect halves[2] = { {73,336,154,50}, {239,336,154,50} };
inline Rect egg(int i) { return {93, 124 + i * 66, 280, 56}; }
inline Rect badge(int i) { return i < 8 ? Rect{49 + (i % 4) * 94, 104 + (i / 4) * 92, 86, 84} : Rect{133, 294, 200, 62}; }
inline Rect rowRect(int i, int h) { return {48, 92 + i * (h + 6), 370, h}; }

inline uint16_t typeColor(uint8_t type) {
  static const uint16_t colors[] = { 0xC618,0xBDD5,0xFB88,0x4D9F,0xFE8A,0x5E8C,0x9F3B,0xD28A,0xB2D8,0xDDEC,0xA5DF,0xFB73,0xAE06,0xBD0B,0x7AF3,0x6A1F,0x72CA,0xAD96,0xFD99 };
  return colors[type < sizeof(colors) / sizeof(colors[0]) ? type : 0];
}

inline WorldText itemText(BagItem i) { return (WorldText)(W_GOOD_BALL + (i < BAG_COUNT ? i : 0)); }
static_assert(W_STONE - W_GOOD_BALL + 1 == BAG_COUNT, "One name per item");
inline const char *itemName(BagItem i) { return W(itemText(i)); }
inline void itemIcon(View &v, BagItem i, int x, int y) {
  if (i == BAG_GOOD_BALL) balls::ball(v, x, y, 15, rgb(70,140,235));
  else if (i == BAG_GREAT_BALL) balls::ball(v, x, y, 15, rgb(170,90,220));
  else if (i == BAG_TREAT) {
    v.oval(x, y, 14, 14, rgb(226,166,92));
    for (int k = 0; k < 4; k++) v.oval(x - 6 + (k % 2) * 11, y - 5 + (k / 2) * 10, 2, 2, ink);
  } else {
    for (int r = -14; r <= 14; r++) v.span(x - (14 - abs(r)), y + r, 2 * (14 - abs(r)) + 1, r < 0 ? 0x9FFE : 0x4E1B);
  }
}

inline void weatherIcon(View &v, encounter::Weather w, int x, int y) {
  if (w == encounter::SUN) {
    for (int i = 0; i < 8; i++) {
      const float a = i * 0.7854f;
      v.oval(x + (int)(15 * cosf(a)), y + (int)(15 * sinf(a)), 3, 3, gold);
    }
    v.oval(x, y, 9, 9, gold);
    return;
  }
  if (w == encounter::WIND) {
    for (int i = 0; i < 3; i++) v.panel({x - 15 + i * 4, y - 9 + i * 8, 26 - i * 3, 4}, 2, cream);
    return;
  }
  v.oval(x - 6, y - 3, 9, 7, cream);
  v.oval(x + 5, y - 5, 10, 9, cream);
  v.panel({x - 14, y - 3, 29, 8}, 4, cream);
  if (w == encounter::RAIN) for (int i = 0; i < 3; i++) v.panel({x - 9 + i * 8, y + 8, 3, 8}, 1, 0x5D9F);
}

inline void eggPicture(View &v, int cx, int cy, int percent) {
  v.oval(cx, cy + 58, 58, 9, 0x552c);
  v.oval(cx, cy, 46, 58, ink);
  v.oval(cx, cy, 43, 55, cream);
  v.oval(cx - 14, cy - 20, 9, 8, mint);
  v.oval(cx + 16, cy + 4, 11, 9, mint);
  v.oval(cx - 12, cy + 25, 8, 7, mint);
  static const int8_t crack[][2] = { {-40,-4},{-28,6},{-18,-7},{-6,7},{6,-6},{17,8},{28,-5},{40,4} };
  const int parts = percent * 7 / 100;  // skorupka peka w miare spaceru
  for (int i = 0; i < parts; i++)
    for (int k = 0; k <= 12; k++) {
      const int x = crack[i][0] + (crack[i + 1][0] - crack[i][0]) * k / 12;
      const int y = crack[i][1] + (crack[i + 1][1] - crack[i][1]) * k / 12;
      v.panel({cx + x - 1, cy + y - 1, 3, 3}, 0, ink);
    }
}

inline void drawHub(View &v, bool eggReady) {
  v.scene(false);
  pages::heading(v, W(W_ADVENTURE));
  static const WorldText names[5] = { W_TRAVEL, W_INCUBATOR, W_LEAGUE, W_ALBUM, W_TOGETHER };
  const uint16_t colors[5] = { gold, mint, ice, cream, 0xfdb8 };
  for (int i = 0; i < 5; i++) v.button(hub[i], W(names[i]), colors[i], 22);
  v.button(hub[5], "East Blue", gold, 22);
  if (eggReady) v.oval(hub[1].x + hub[1].w - 14, hub[1].y + 13, 8, 8, balls::heartRed);
}

struct TravelView {
  uint8_t region;
  bool current, everywhere;
  uint16_t found, total;
  encounter::Weather weather;
  const char *chainName;
  uint8_t chain;
  uint16_t steps;   // do spotkania, 0 = ktos czeka
  const uint8_t *thumbs[3];
  bool known[3];
};
inline void drawTravel(View &v, const TravelView &t) {
  v.scene(false);
  pages::heading(v, t.everywhere ? W(W_EVERYWHERE) : regions[t.region - 1].name);
  for (int i = 0; i < 3; i++) {
    v.panel({69 + i * 112, 88, 104, 92}, 20, cream);
    balls::portrait(v, t.thumbs[i], 121 + i * 112, 134, 76, !t.known[i]);
  }
  char s[64];
  v.panel({53, 188, 360, 138}, 22, ink);
  snprintf(s, sizeof s, W(W_FOUND_FMT), (unsigned)t.found, (unsigned)t.total);
  v.label(233, 208, 330, 19, s, gold);
  weatherIcon(v, t.weather, 88, 240);
  static const WorldText sky[encounter::WEATHER_COUNT] = { W_CLEAR, W_SUN, W_RAIN, W_WIND };
  v.label(252, 239, 270, 18, W(sky[t.weather]));
  if (t.steps) snprintf(s, sizeof s, W(W_NEXT_FMT), (unsigned)t.steps);
  else snprintf(s, sizeof s, "%s", W(W_NEARBY));
  v.label(233, 271, 330, 18, s);
  if (t.chain > 1) {
    snprintf(s, sizeof s, W(W_CHAIN_FMT), t.chainName, (unsigned)t.chain);
    v.label(233, 303, 330, 18, s, mint);
  }
  v.button(mainButton, W(t.current ? W_HERE : W_GO), t.current ? ice : gold, 21);
}

inline void drawEggPick(View &v) {
  v.scene(false);
  pages::heading(v, W(W_INCUBATOR));
  v.panel({73, 84, 320, 32}, 15, ink);
  v.label(233, 100, 300, 18, W(W_EGG_PICK), gold);
  char s[32];
  for (int i = 0; i < 3; i++) {
    const Rect r = egg(i);
    v.button(r, "", i == 0 ? mint : i == 1 ? ice : gold);
    snprintf(s, sizeof s, W(W_STEPS_FMT), (unsigned)Adventure::goalOf(i));
    v.label(r.cx() - 24, r.cy(), 190, 22, s, ink);
    for (int k = 0; k <= i; k++) v.label(r.x + r.w - 28 - k * 21, r.cy(), 22, 24, "*", ink);
  }
  v.label(233, 344, 320, 17, W(W_EGG_HINT));
}
inline void drawEgg(View &v, uint16_t left, uint16_t goal) {
  v.scene(false);
  pages::heading(v, W(W_INCUBATOR));
  eggPicture(v, 233, 168, (goal - left) * 100 / goal);
  char s[48];
  v.panel({63, 252, 340, 66}, 20, ink);
  if (left) snprintf(s, sizeof s, W(W_LEFT_FMT), (unsigned)left);
  v.label(233, 276, 316, 21, left ? s : W(W_EGG_READY), gold);
  v.meter(233, 296, 280, goal - left, goal, mint);
  if (!left) v.button(mainButton, W(W_HATCH), mint, 22);
}
inline void drawHatched(View &v, const uint8_t *thumb, const char *name, bool shiny, WorldText where) {
  v.scene(false);
  pages::heading(v, W(W_A_HATCH));
  v.oval(233, 246, 92, 13, 0x354c);
  balls::portrait(v, thumb, 233, 174, 138);
  char s[48];
  snprintf(s, sizeof s, "%s%s", shiny ? "* " : "", name);
  v.panel({73, 268, 320, 60}, 20, ink);
  v.label(233, 286, 300, 22, s, gold);
  v.label(233, 311, 300, 17, W(where));
  v.button(mainButton, "OK", mint, 21);
}

inline void medal(View &v, int x, int y, int r, uint8_t type, bool won) {
  v.oval(x, y, r, r, ink);
  v.oval(x, y, r - 3, r - 3, won ? typeColor(type) : track);
  if (won) v.oval(x - r / 3, y - r / 3, r / 4, r / 5, cream);
  else v.label(x, y, r * 2, r, "?", ice);
}
inline void drawLeague(View &v, uint16_t badges) {
  v.scene(false, true);
  pages::heading(v, W(W_LEAGUE));
  for (int i = 0; i < league::CHALLENGES; i++) {
    const auto &c = league::challenge(i);
    const Rect r = badge(i);
    const bool won = badges & (1 << i), open = league::unlocked(badges, i);
    v.panel(r, 18, i == league::FINAL ? (open ? gold : ice) : cream);
    if (i == league::FINAL) {
      medal(v, r.x + 34, r.cy(), 21, TYPE_ELECTRIC, won);
      v.label(r.x + 122, r.cy(), 140, 22, W(W_FINAL), ink);
      continue;
    }
    medal(v, r.cx(), r.y + 34, 23, c.type, won);
    v.label(r.cx(), r.y + 70, 78, 14, c.name, ink);
  }
}
// thumbs: stworki lidera
inline void drawLeader(View &v, uint8_t i, uint16_t badges, uint8_t level, const uint8_t *const *thumbs, const char *type, const char *useful) {
  const auto &c = league::challenge(i);
  const bool open = league::unlocked(badges, i);
  v.scene(false, true);
  pages::heading(v, c.name);
  const int n = league::teamSize(c);
  for (int k = 0; k < n; k++) {
    const int x = 233 + (2 * k - n + 1) * 44;
    v.panel({x - 41, 92, 82, 82}, 18, cream);
    balls::portrait(v, thumbs[k], x, 133, 64);
  }
  char s[56];
  v.panel({63, 188, 340, 132}, 22, ink);
  snprintf(s, sizeof s, "%s   %s %u", c.type == TYPE_NONE ? W(W_MIXED) : type, gLang == LANG_PL ? "Poz." : "Lv.", (unsigned)level);
  v.label(233, 212, 310, 20, s, c.type == TYPE_NONE ? gold : typeColor(c.type));
  if (c.useful != TYPE_NONE) {
    snprintf(s, sizeof s, W(W_HELPS_FMT), useful);
    v.label(233, 249, 310, 19, s);
  }
  if (!open) v.label(233, 290, 310, 18, W(W_FINAL_LOCK), gold);
  else if (badges & (1 << i)) v.label(233, 290, 310, 18, W(W_HAVE_BADGE), mint);
  v.button(mainButton, T(S_FIGHT), open ? gold : 0x94f3, 22);
}

struct AlbumLine { const uint8_t *thumb; const char *kind, *what; char date[12]; };
inline void drawAlbum(View &v, const AlbumLine *lines, int n, int page, int total) {
  v.scene(false);
  pages::heading(v, W(W_ALBUM));
  if (!n) {
    v.panel({58, 170, 350, 62}, 22, ink);
    v.label(233, 201, 326, 20, W(W_ALBUM_EMPTY), gold);
  }
  for (int i = 0; i < n; i++) {
    const Rect r = rowRect(i, 54);
    v.panel(r, 17, cream);
    if (lines[i].thumb) balls::portrait(v, lines[i].thumb, r.x + 34, r.cy(), 46);
    else v.label(r.x + 34, r.cy(), 30, 26, "*", track);
    v.label(r.x + 194, r.y + 17, 230, 18, lines[i].what, ink);
    v.label(r.x + 194, r.y + 39, 230, 15, lines[i].kind, track);
    v.label(r.x + 336, r.cy(), 54, 14, lines[i].date, track);
  }
  v.button(halves[1], W(W_GOALS), gold, 20);
  char s[16];
  snprintf(s, sizeof s, "%d / %d", page + 1, total);
  if (total > 1) v.button(halves[0], s, ice, 19);
}

inline WorldText goalText(Goal g) { return (WorldText)(W_G_DEX10 + g); }
static_assert(W_G_CHAMPION - W_G_DEX10 + 1 == GOAL_COUNT, "One text per goal");
inline WorldText companionText(uint8_t id) { return (WorldText)(W_C_NONE + (id < COMP_COUNT ? id : 0)); }
static_assert(W_C_GLASSES - W_C_NONE + 1 == COMP_COUNT, "One name per companion");
inline WorldText albumText(uint8_t kind) { return (WorldText)(W_A_NEW + (kind ? kind - 1 : 0)); }
static_assert(W_A_GOAL - W_A_NEW + 2 == ALBUM_KIND_COUNT, "One text per event");

inline void drawGoals(View &v, const Adventure &a, int page) {
  v.scene(false);
  pages::heading(v, W(W_GOALS));
  const Goal next = a.nextGoal();
  char s[32];
  for (int i = 0; i < 4 && page * 4 + i < GOAL_COUNT; i++) {
    const Goal g = (Goal)(page * 4 + i);
    const Rect r = rowRect(i, 54);
    const bool done = a.goalDone(g);
    const uint32_t target = Adventure::goalTarget(g);
    uint32_t have = a.goalProgress(g);
    if (have > target || done) have = target;
    v.panel(r, 17, done ? mint : g == next ? gold : cream);
    v.label(r.x + 130, r.y + 19, 226, 18, W(goalText(g)), ink);
    const uint8_t prize = Adventure::goalCompanion(g);
    v.label(r.x + 292, r.y + 19, 118, 14, prize ? W(companionText(prize)) : itemName(BAG_STONE), track);
    v.meter(r.x + 130, r.y + 36, 210, (int)(have * 100 / target), 100, done ? ink : balls::heartRed);
    snprintf(s, sizeof s, "%lu/%lu", (unsigned long)have, (unsigned long)target);
    v.label(r.x + 292, r.y + 40, 110, 14, s, ink);
  }
  snprintf(s, sizeof s, "%d / %d", page + 1, (GOAL_COUNT + 3) / 4);
  v.button(halves[0], s, ice, 19);
  v.button(halves[1], W(W_ALBUM), gold, 20);
}

inline void drawTogether(View &v, const char *notice) {
  v.scene(false);
  pages::heading(v, W(W_TOGETHER));
  v.button(hub[0], W(W_A_RAID), gold, 23);
  v.button(hub[1], W(W_A_GIFT), mint, 23);
  v.panel({53, 212, 360, 84}, 22, ink);
  v.label(233, 236, 336, 18, notice ? notice : W(W_BOTH_PICK), gold);
  v.label(233, 270, 336, 17, W(W_TRUST));
}

inline void drawBag(View &v, const Adventure &a, WorldText hint) {
  v.scene(false, true);
  pages::heading(v, W(W_MORE));
  v.label(233, 101, 330, 17, W(hint));
  char s[12];
  for (int i = 0; i < BAG_COUNT; i++) {
    const Rect r = pages::item(i);
    const int n = a.items((BagItem)i);
    v.panel(r, 19, n ? cream : ice);
    itemIcon(v, (BagItem)i, r.cx() - 24, r.y + 28);
    const int later = a.waiting((BagItem)i);  // nagroda czeka na miejsce
    if (later) snprintf(s, sizeof s, "x%d +%d", n, later);
    else snprintf(s, sizeof s, "x%d", n);
    v.label(r.cx() + 24, r.y + 28, 65, 21, s, ink);
    v.label(r.cx(), r.y + 64, 156, 17, itemName((BagItem)i), ink);
  }
}
}  // namespace advui
