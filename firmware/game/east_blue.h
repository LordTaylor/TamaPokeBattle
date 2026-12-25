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
  {"Smoker", {110,98,106,88,30,TYPE_FLYING,TYPE_POISON}, {"Gust","Smoke"}, {"Podmuch","Dym"}},
  {"Chopper", {100,101,93,105,30,TYPE_ICE,TYPE_FIGHTING}, {"Snowball","Hoof kick"}, {"Śnieżka","Kopnięcie"}},
  {"Horn Point", {120,111,97,125,30,TYPE_GROUND,TYPE_STEEL}, {"Dig","Antlers"}, {"Wykop","Poroże"}},
  {"Heavy Point", {138,124,111,89,30,TYPE_FIGHTING,TYPE_ROCK}, {"Power fist","Rock smash"}, {"Moc pięści","Kruszenie"}},
  {"Monster Point", {165,140,123,80,30,TYPE_DARK,TYPE_FIGHTING}, {"Roar","Giant punch"}, {"Ryk","Wielki cios"}}
};
constexpr int chopper = 6, count = chopper+1;
constexpr int forms = sizeof(crew)/sizeof(crew[0]);
constexpr int formAt(int hero, int wins) {
  return hero==chopper ? hero+(wins>=1)+(wins>=3)+(wins>=5) : hero;
}
enum Mode { Pick, Fight, Result };
struct Voyage {
  Mode mode = Pick;
  int hero = 0, stage = 0, retries = 0;
  int paused = -1;  // hero whose voyage waits at the saved stop, -1 = none
  BattleRuntime battle{};
  BattleTurnResult turn{};
  uint32_t started = 0;
  bool animating = false;
  int rival() const { return stage + (stage >= hero); }
  int form() const { return formAt(hero,mode==Pick ? 0 : stage); }
  bool evolving() const {
    return mode==Result && turn.playerWon && form()!=formAt(hero,stage+1);
  }
  bool complete() const { return stage == count-2 && turn.playerWon; }
  void select(int by) {
    if (mode == Pick) hero = (hero+by+count)%count;
  }
  bool waiting() const { return mode == Pick && paused == hero; }
  // Back to the roster after a duel. The next fight with the same hero carries on from here.
  void pause() {
    if (mode != Result) return;
    paused = complete() ? -1 : hero;
    if (!complete()) nextStop();
    mode = Pick;
  }
  void nextStop() {
    if (turn.playerWon) { ++stage; retries = 0; }
    else if (retries < 3) ++retries;
  }
  void advance() {
    if (mode == Fight) return;
    if (mode == Pick) {
      if (paused != hero) stage = retries = 0;
      paused = -1;
    }
    else if (complete()) { mode = Pick; return; }
    else nextStop();
    // Short, increasingly challenging stops. Rematches ease this stop only.
    BattleStats opponent = crew[rival()].stats;
    opponent.level = 21 + stage - retries*4;
    battle = beginBattleRuntime(crew[form()].stats,opponent);
    turn = {};
    mode = Fight;
    animating = false;
  }
  void play(BattleAction move, uint8_t roll, uint32_t now) {
    if (mode != Fight || animating || (move == BATTLE_REST && !battle.restUsesLeft)) return;
    // Doctor's medicine adds up to 10% before the standard rest and counterattack.
    uint16_t bonus = 0;
    if (hero==chopper && move==BATTLE_REST) {
      if (battle.playerHp==battle.playerMaxHp) return;
      bonus = battle.playerMaxHp/10;
      if (bonus > battle.playerMaxHp-battle.playerHp) bonus = battle.playerMaxHp-battle.playerHp;
      battle.playerHp += bonus;
    }
    turn = stepBattle(battle,move,roll);
    turn.playerHeal += bonus;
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
