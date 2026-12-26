#pragma once
#include "battle_moves.h"

namespace pocket {
struct Rect {
  int x, y, w, h;
  bool hit(int px, int py) const {
    return px >= x && px < x+w && py >= y && py < y+h;
  }
  int away(int px, int py) const {  // squared distance to the nearest edge, 0 inside
    const int dx = px < x ? x-px : px >= x+w ? px-x-w+1 : 0, dy = py < y ? y-py : py >= y+h ? py-y-h+1 : 0;
    return dx*dx+dy*dy;
  }
  int cx() const { return x+w/2; }
  int cy() const { return y+h/2; }
};
// A finger is wider than the gap between two buttons: a press just beside them goes to the nearest one.
constexpr int SLACK = 10;
template <class Layout> int nearest(int x, int y, int n, Layout layout) {
  int best = -1, close = SLACK*SLACK+1;
  for (int i=0; i<n; ++i) {
    const int d = layout(i).away(x,y);
    if (d < close) { close = d; best = i; }
  }
  return best;
}
// Looks like its Rect, but answers in a larger area around it.
struct WideButton : Rect {
  Rect area;
  constexpr WideButton(Rect face, Rect area) : Rect(face), area(area) {}
  bool hit(int px, int py) const { return area.hit(px,py); }
};
enum Home { Food, Play, Sleep, Wash, Fight, Team, Box, Profile, Settings, Help, HomeCount };
constexpr int homeCard(int action) { return action == Box ? 11 : action == Team ? 10 : 0; }
constexpr Rect home[HomeCount] = {
  {40,262,88,45}, {139,262,89,45}, {238,262,88,45}, {336,262,88,45},
  {58,324,108,52}, {174,324,118,52}, {300,324,108,52}, {158,387,150,46},
  {106,387,44,44}, {316,387,44,44}
};
// Small red button above the joy panel, after the player kept the form.
constexpr WideButton evolve{{316,84,88,36}, {304,76,112,48}};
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
  const int i = nearest(x,y,n+2,[&](int at) { return at<n ? row[at].rect : at==n ? dodge : rest; });
  if (i < 0) return false;
  action = i<n ? row[i].action : i==n ? BATTLE_DODGE : BATTLE_REST;
  return true;
}
}
