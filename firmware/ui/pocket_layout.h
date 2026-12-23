#pragma once
#include "battle_moves.h"

namespace pocket {
struct Rect {
  int x, y, w, h;
  bool hit(int px, int py) const {
    return px >= x && px < x+w && py >= y && py < y+h;
  }
  int cx() const { return x+w/2; }
  int cy() const { return y+h/2; }
};
enum Home { Food, Play, Sleep, Wash, Fight, Team, Box, Profile, HomeCount };
constexpr int homeCard(int action) { return action == Box ? 11 : action == Team ? 10 : 0; }
constexpr Rect home[HomeCount] = {
  {40,262,88,45}, {139,262,89,45}, {238,262,88,45}, {336,262,88,45},
  {58,324,108,52}, {174,324,118,52}, {300,324,108,52}, {158,387,150,46}
};
constexpr Rect keep{75,300,316,52}, collect{96,365,274,49};
constexpr Rect menu{185,179,96,44}, escape{171,414,124,39};
constexpr Rect dodge{95,363,130,43}, rest{241,363,130,43};
struct Move { Rect rect; BattleAction action; };
inline int moves(const BattleStats &stats, bool plain, Move out[3]) {
  if (plain) {
    out[0] = {{47,272,120,75}, BATTLE_ATTACK_QUICK};
    out[1] = {{173,272,120,75}, BATTLE_ATTACK};
    out[2] = {{299,272,120,75}, BATTLE_ATTACK_HEAVY};
    return 3;
  }
  out[0] = {{56,272,168,75}, BATTLE_ATTACK_TYPE_A};
  out[1] = {{242,272,168,75}, battleTypeMove(stats,1) ? BATTLE_ATTACK_TYPE_B : BATTLE_ATTACK};
  return 2;
}
inline bool actionAt(const BattleStats &stats, bool plain, int x, int y, BattleAction &action) {
  Move row[3];
  int n = moves(stats,plain,row);
  for (int i=0; i<n; ++i) {
    if (row[i].rect.hit(x,y)) { action=row[i].action; return true; }
  }
  if (dodge.hit(x,y)) { action=BATTLE_DODGE; return true; }
  if (rest.hit(x,y)) { action=BATTLE_REST; return true; }
  return false;
}
}
