#include "battle_moves.h"
#include "dex.h"

namespace {
// Second type attack for species that would otherwise have only one, indexed by TYPE_*.
// Ghost is decided separately (needs the stats); Fire and Flying stay with their own move.
const uint8_t COVERAGE[TYPE_FAIRY + 1] = {
    TYPE_NONE,      // none
    TYPE_FIGHTING,  // normal
    TYPE_NONE,      // fire
    TYPE_ICE,       // water
    TYPE_STEEL,     // electric
    TYPE_POISON,    // grass
    TYPE_WATER,     // ice
    TYPE_ROCK,      // fighting
    TYPE_DARK,      // poison
    TYPE_ROCK,      // ground
    TYPE_NONE,      // flying
    TYPE_GHOST,     // psychic
    TYPE_FIGHTING,  // bug
    TYPE_GROUND,    // rock
    TYPE_NONE,      // ghost (see ghostCoverage)
    TYPE_FIRE,      // dragon
    TYPE_FIGHTING,  // dark
    TYPE_ROCK,      // steel
    TYPE_PSYCHIC,   // fairy
};

uint8_t ghostCoverage(const BattleStats &stats) {
  return stats.atk < stats.spe ? TYPE_PSYCHIC : TYPE_DARK;
}

uint8_t coverageFor(const BattleStats &stats, uint8_t type) {
  if (type == TYPE_GHOST) return ghostCoverage(stats);
  return type <= TYPE_FAIRY ? COVERAGE[type] : (uint8_t)TYPE_NONE;
}
}  // namespace

uint8_t battleTypeMove(const BattleStats &stats, uint8_t slot) {
  uint8_t moves[BATTLE_TYPE_SLOTS] = { TYPE_NONE, TYPE_NONE };
  uint8_t count = 0;
  if (stats.type1 == TYPE_GHOST || stats.type2 == TYPE_GHOST) {
    // every Ghost gets Dark; a single-type Ghost that is not a physical attacker gets Psychic instead
    const bool single = stats.type1 == TYPE_NONE || stats.type2 == TYPE_NONE || stats.type1 == stats.type2;
    moves[0] = TYPE_GHOST;
    moves[1] = single ? ghostCoverage(stats) : (uint8_t)TYPE_DARK;
    return slot < BATTLE_TYPE_SLOTS ? moves[slot] : (uint8_t)TYPE_NONE;
  }
  if (stats.type1 != TYPE_NONE && stats.type1 != TYPE_NORMAL) moves[count++] = stats.type1;
  if (stats.type2 != TYPE_NONE && stats.type2 != TYPE_NORMAL && stats.type2 != stats.type1 &&
      count < BATTLE_TYPE_SLOTS) {
    moves[count++] = stats.type2;
  }
  if (count == 0) {
    moves[0] = coverageFor(stats, TYPE_NORMAL);  // pure Normal: one Fighting move
  } else if (count == 1) {
    uint8_t extra = coverageFor(stats, moves[0]);
    if (extra != TYPE_NONE && extra != moves[0]) moves[1] = extra;
  }
  return slot < BATTLE_TYPE_SLOTS ? moves[slot] : (uint8_t)TYPE_NONE;
}

bool battleIsTypeAttack(BattleAction action) {
  return action == BATTLE_ATTACK_TYPE_A || action == BATTLE_ATTACK_TYPE_B;
}

uint8_t battleMoveType(const BattleStats &stats, BattleAction action) {
  switch (action) {
    case BATTLE_ATTACK:
    case BATTLE_ATTACK_QUICK:
    case BATTLE_ATTACK_HEAVY: return TYPE_NORMAL;
    case BATTLE_ATTACK_TYPE_A: return battleTypeMove(stats, 0);
    case BATTLE_ATTACK_TYPE_B: return battleTypeMove(stats, 1);
    default: return TYPE_NONE;
  }
}

BattleAction battleUsableAction(const BattleStats &stats, BattleAction action) {
  if (battleIsTypeAttack(action) && battleMoveType(stats, action) == TYPE_NONE) return BATTLE_ATTACK;
  return action;
}

uint8_t battleMatchups(uint8_t type1, uint8_t type2, bool weak, uint8_t out[BATTLE_MATCHUP_MAX]) {
  uint8_t pct[BATTLE_MATCHUP_MAX];
  uint8_t count = 0;
  for (uint8_t attack = TYPE_NORMAL; attack <= TYPE_FAIRY; attack++) {
    const uint8_t value = battleTypeEffectPct(attack, type1, type2);
    if (weak ? value <= 100 : value >= 100) continue;
    uint8_t pos = count++;
    // insertion sort: weak = highest first, resist = lowest first
    while (pos > 0 && (weak ? pct[pos - 1] < value : pct[pos - 1] > value)) {
      pct[pos] = pct[pos - 1];
      out[pos] = out[pos - 1];
      pos--;
    }
    pct[pos] = value;
    out[pos] = attack;
  }
  return count;
}
