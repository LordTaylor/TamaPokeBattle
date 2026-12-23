#pragma once
#include "battle_moves.h"
#include "dex.h"

// Local roster indexes never enter the national dex, save or radio packets.
namespace east {
struct Fighter {
  const char *name;
  BattleStats stats;
  const char *en[2], *pl[2];
};
constexpr Fighter crew[] = {
  {"Luffy", {115,106,88,96,30,TYPE_FIGHTING,TYPE_NORMAL}, {"Gum punch","Stretch"}, {"Gumowa pięść","Rozciąganie"}},
  {"Zoro", {104,112,96,82,30,TYPE_STEEL,TYPE_DARK}, {"Three swords","Night slash"}, {"Trzy miecze","Mrok"}},
  {"Nami", {92,106,92,115,30,TYPE_ELECTRIC,TYPE_WATER}, {"Thunder","Rain kick"}, {"Piorun","Ulewa"}},
  {"Usopp", {102,108,95,96,30,TYPE_GRASS,TYPE_FIRE}, {"Seed shot","Fire star"}, {"Nasiono","Ognista kula"}},
  {"Sanji", {100,107,88,109,30,TYPE_FIGHTING,TYPE_FIRE}, {"High kick","Flame kick"}, {"Wykop","Żar"}},
  {"Smoker", {110,98,106,88,30,TYPE_FLYING,TYPE_POISON}, {"Gust","Smoke"}, {"Podmuch","Dym"}}
};
constexpr int count = sizeof(crew)/sizeof(crew[0]);
enum Mode { Pick, Fight, Result };
struct Voyage {
  Mode mode = Pick;
  int hero = 0, stage = 0, retries = 0;
  BattleRuntime battle{};
  BattleTurnResult turn{};
  uint32_t started = 0;
  bool animating = false;
  int rival() const { return stage + (stage >= hero); }
  bool complete() const { return stage == count-2 && turn.playerWon; }
  void select(int by) {
    if (mode == Pick) hero = (hero+by+count)%count;
  }
  void advance() {
    if (mode == Fight) return;
    if (mode == Pick) stage = retries = 0;
    else if (complete()) { mode = Pick; return; }
    else if (turn.playerWon) { ++stage; retries = 0; }
    else if (retries < 3) ++retries;
    // Short, increasingly challenging stops. Rematches ease this stop only.
    BattleStats opponent = crew[rival()].stats;
    opponent.level = 21 + stage - retries*4;
    battle = beginBattleRuntime(crew[hero].stats,opponent);
    turn = {};
    mode = Fight;
    animating = false;
  }
  void play(BattleAction move, uint8_t roll, uint32_t now) {
    if (mode != Fight || animating || (move == BATTLE_REST && !battle.restUsesLeft)) return;
    turn = stepBattle(battle,move,roll);
    started = now;
    animating = true;
  }
  void tick(uint32_t now) {
    if (animating && now-started >= 900) {
      animating = false;
      if (turn.battleEnded) mode = Result;
    }
  }
};
}
