#include "battle.h"
#include "battle_core.h"
#include "battle_moves.h"
#include "rarity.h"

namespace {
constexpr uint8_t MAX_BATTLE_ROUNDS = 50;
constexpr uint8_t MAX_TURN_ROUNDS = battle_core::MAX_TURN_ROUNDS;

uint16_t hpFor(const BattleStats &stats) {
  if (stats.hp > 0) return stats.hp;
  return (uint16_t)(18 + stats.level * 3 + stats.def / 2);
}

uint8_t clampedLuck(uint8_t luck) {
  return luck > 99 ? 99 : luck;
}

int8_t typeRelation(uint8_t attackType, uint8_t defendType) {
  if (attackType == TYPE_NONE || defendType == TYPE_NONE) return 0;
  switch (attackType) {
    case TYPE_NORMAL:
      if (defendType == TYPE_ROCK || defendType == TYPE_STEEL) return -1;
      if (defendType == TYPE_GHOST) return -2;
      return 0;
    case TYPE_FIRE:
      if (defendType == TYPE_BUG || defendType == TYPE_STEEL || defendType == TYPE_GRASS || defendType == TYPE_ICE) return 1;
      if (defendType == TYPE_ROCK || defendType == TYPE_FIRE || defendType == TYPE_WATER || defendType == TYPE_DRAGON) return -1;
      return 0;
    case TYPE_WATER:
      if (defendType == TYPE_GROUND || defendType == TYPE_ROCK || defendType == TYPE_FIRE) return 1;
      if (defendType == TYPE_WATER || defendType == TYPE_GRASS || defendType == TYPE_DRAGON) return -1;
      return 0;
    case TYPE_ELECTRIC:
      if (defendType == TYPE_FLYING || defendType == TYPE_WATER) return 1;
      if (defendType == TYPE_GRASS || defendType == TYPE_ELECTRIC || defendType == TYPE_DRAGON) return -1;
      if (defendType == TYPE_GROUND) return -2;
      return 0;
    case TYPE_GRASS:
      if (defendType == TYPE_GROUND || defendType == TYPE_ROCK || defendType == TYPE_WATER) return 1;
      if (defendType == TYPE_FLYING || defendType == TYPE_POISON || defendType == TYPE_BUG ||
          defendType == TYPE_STEEL || defendType == TYPE_FIRE || defendType == TYPE_GRASS ||
          defendType == TYPE_DRAGON) return -1;
      return 0;
    case TYPE_ICE:
      if (defendType == TYPE_FLYING || defendType == TYPE_GROUND || defendType == TYPE_GRASS || defendType == TYPE_DRAGON) return 1;
      if (defendType == TYPE_STEEL || defendType == TYPE_FIRE || defendType == TYPE_WATER || defendType == TYPE_ICE) return -1;
      return 0;
    case TYPE_FIGHTING:
      if (defendType == TYPE_NORMAL || defendType == TYPE_ROCK || defendType == TYPE_STEEL ||
          defendType == TYPE_ICE || defendType == TYPE_DARK) return 1;
      if (defendType == TYPE_FLYING || defendType == TYPE_POISON || defendType == TYPE_BUG ||
          defendType == TYPE_PSYCHIC || defendType == TYPE_FAIRY) return -1;
      if (defendType == TYPE_GHOST) return -2;
      return 0;
    case TYPE_POISON:
      if (defendType == TYPE_GRASS || defendType == TYPE_FAIRY) return 1;
      if (defendType == TYPE_POISON || defendType == TYPE_GROUND || defendType == TYPE_ROCK || defendType == TYPE_GHOST) return -1;
      if (defendType == TYPE_STEEL) return -2;
      return 0;
    case TYPE_GROUND:
      if (defendType == TYPE_POISON || defendType == TYPE_ROCK || defendType == TYPE_STEEL ||
          defendType == TYPE_FIRE || defendType == TYPE_ELECTRIC) return 1;
      if (defendType == TYPE_BUG || defendType == TYPE_GRASS) return -1;
      if (defendType == TYPE_FLYING) return -2;
      return 0;
    case TYPE_FLYING:
      if (defendType == TYPE_FIGHTING || defendType == TYPE_BUG || defendType == TYPE_GRASS) return 1;
      if (defendType == TYPE_ROCK || defendType == TYPE_STEEL || defendType == TYPE_ELECTRIC) return -1;
      return 0;
    case TYPE_PSYCHIC:
      if (defendType == TYPE_FIGHTING || defendType == TYPE_POISON) return 1;
      if (defendType == TYPE_STEEL || defendType == TYPE_PSYCHIC) return -1;
      if (defendType == TYPE_DARK) return -2;
      return 0;
    case TYPE_BUG:
      if (defendType == TYPE_GRASS || defendType == TYPE_PSYCHIC || defendType == TYPE_DARK) return 1;
      if (defendType == TYPE_FIGHTING || defendType == TYPE_FLYING || defendType == TYPE_POISON ||
          defendType == TYPE_GHOST || defendType == TYPE_STEEL || defendType == TYPE_FIRE ||
          defendType == TYPE_FAIRY) return -1;
      return 0;
    case TYPE_ROCK:
      if (defendType == TYPE_FLYING || defendType == TYPE_BUG || defendType == TYPE_FIRE || defendType == TYPE_ICE) return 1;
      if (defendType == TYPE_FIGHTING || defendType == TYPE_GROUND || defendType == TYPE_STEEL) return -1;
      return 0;
    case TYPE_GHOST:
      if (defendType == TYPE_GHOST || defendType == TYPE_PSYCHIC) return 1;
      if (defendType == TYPE_DARK) return -1;
      if (defendType == TYPE_NORMAL) return -2;
      return 0;
    case TYPE_DRAGON:
      if (defendType == TYPE_DRAGON) return 1;
      if (defendType == TYPE_STEEL) return -1;
      if (defendType == TYPE_FAIRY) return -2;
      return 0;
    case TYPE_DARK:
      if (defendType == TYPE_GHOST || defendType == TYPE_PSYCHIC) return 1;
      if (defendType == TYPE_FIGHTING || defendType == TYPE_DARK || defendType == TYPE_FAIRY) return -1;
      return 0;
    case TYPE_STEEL:
      if (defendType == TYPE_ROCK || defendType == TYPE_ICE || defendType == TYPE_FAIRY) return 1;
      if (defendType == TYPE_STEEL || defendType == TYPE_FIRE || defendType == TYPE_WATER || defendType == TYPE_ELECTRIC) return -1;
      return 0;
    case TYPE_FAIRY:
      if (defendType == TYPE_FIGHTING || defendType == TYPE_DRAGON || defendType == TYPE_DARK) return 1;
      if (defendType == TYPE_POISON || defendType == TYPE_STEEL || defendType == TYPE_FIRE) return -1;
      return 0;
  }
  return 0;
}

uint8_t effectPctFor(uint8_t attackType, uint8_t defendType1, uint8_t defendType2) {
  uint32_t pct = 100;
  const uint8_t defendTypes[2] = { defendType1, defendType2 };
  bool anySuper = false;
  bool anyResisted = false;
  for (uint8_t i = 0; i < 2; i++) {
    int8_t relation = typeRelation(attackType, defendTypes[i]);
    if (relation > 0) { pct = pct * 120 / 100; anySuper = true; }
    else if (relation == -1) { pct = pct * 85 / 100; anyResisted = true; }
    else if (relation == -2) { pct = pct * 70 / 100; anyResisted = true; }
  }
  if (anySuper && anyResisted) pct = 100;  // one weakness cancels one resistance, like 2 x 0.5 in the games
  if (pct < 1) pct = 1;
  return pct > 255 ? 255 : (uint8_t)pct;
}

uint16_t applyTypeMultiplier(uint16_t damage, uint8_t moveType, const BattleStats &defender) {
  uint32_t scaled = (uint32_t)damage * effectPctFor(moveType, defender.type1, defender.type2) / 100;
  if (scaled < 1) scaled = 1;
  return scaled > 65535 ? 65535 : (uint16_t)scaled;
}

uint16_t damageFor(const BattleStats &attacker, const BattleStats &defender, uint8_t luck, uint8_t moveType) {
  uint16_t level = attacker.level > 0 ? attacker.level : 1;
  uint32_t pressure = (uint32_t)attacker.atk * (10 + level / 4);
  uint32_t guard = (uint32_t)defender.def + 35;
  uint32_t base = 1 + pressure / guard;
  uint32_t variation = 90 + (clampedLuck(luck) % 21);  // 90..110 %
  uint32_t damage = base * variation / 100;
  if (damage == 0) damage = 1;
  if (damage > 65535) damage = 65535;
  return applyTypeMultiplier((uint16_t)damage, moveType, defender);
}

void applyHit(uint16_t &hpLeft, uint16_t damage, uint16_t &damageTotal) {
  uint16_t dealt = damage > hpLeft ? hpLeft : damage;
  hpLeft -= dealt;
  damageTotal += dealt;
}

uint16_t turnHpFor(const BattleStats &stats) {
  uint16_t level = stats.level > 0 ? stats.level : 1;
  uint32_t scaled = 30 + (uint32_t)level * 5 + stats.def;
  uint16_t legacy = hpFor(stats);
  if (scaled < legacy) scaled = legacy;
  return scaled > 65535 ? 65535 : (uint16_t)scaled;
}

uint16_t cappedTurnDamage(const BattleStats &attacker,
                          const BattleStats &defender,
                          uint16_t defenderMaxHp,
                          uint8_t luck,
                          bool counter,
                          uint8_t powerPct,
                          uint8_t moveType) {
  uint32_t damage = (uint32_t)damageFor(attacker, defender, luck, moveType) * powerPct / 100;
  if (damage == 0) damage = 1;
  if (counter) damage = damage * battle_core::COUNTER_PCT / 100;
  uint32_t cap = (uint32_t)defenderMaxHp * battle_core::TURN_CAP_PCT / 100;
  if (cap < 1) cap = 1;
  if (damage > cap) damage = cap;
  return (uint16_t)damage;
}

bool finished(const BattleRuntime &battle) {
  return battle.playerHp == 0 || battle.enemyHp == 0 || battle.round >= MAX_TURN_ROUNDS;
}

bool winner(const BattleRuntime &battle) {
  if (battle.enemyHp == 0) return true;
  if (battle.playerHp == 0) return false;
  return battle.playerHp >= battle.enemyHp;
}

bool isAttackAction(BattleAction action) {
  return action == BATTLE_ATTACK || action == BATTLE_ATTACK_QUICK || action == BATTLE_ATTACK_HEAVY ||
         battleIsTypeAttack(action);
}

uint8_t attackPowerPct(BattleAction action) {
  if (action == BATTLE_ATTACK_QUICK) return battle_core::POWER_QUICK_PCT;
  if (action == BATTLE_ATTACK_HEAVY) return battle_core::POWER_HEAVY_PCT;
  if (battleIsTypeAttack(action)) return battle_core::POWER_TYPE_PCT;
  return 100;
}

int8_t attackDodgeDelta(BattleAction action) {
  if (action == BATTLE_ATTACK_QUICK) return battle_core::DODGE_QUICK_DELTA;
  if (action == BATTLE_ATTACK_HEAVY) return battle_core::DODGE_HEAVY_DELTA;
  if (battleIsTypeAttack(action)) return battle_core::DODGE_TYPE_DELTA;
  return 0;
}

// Wild Pokemon pick their most effective attack: plain Normal unless a type attack hits harder.
uint8_t enemyMoveType(const BattleStats &enemy, const BattleStats &player) {
  uint8_t best = TYPE_NORMAL;
  uint8_t bestPct = effectPctFor(TYPE_NORMAL, player.type1, player.type2);
  for (uint8_t slot = 0; slot < BATTLE_TYPE_SLOTS; slot++) {
    uint8_t type = battleTypeMove(enemy, slot);
    if (type == TYPE_NONE) continue;
    uint8_t pct = effectPctFor(type, player.type1, player.type2);
    if (pct > bestPct) {
      best = type;
      bestPct = pct;
    }
  }
  return best;
}

uint8_t enemyDodgeChance(const BattleRuntime &battle, BattleAction action) {
  int chance = battle.enemy.spe > battle.player.spe ? battle_core::DODGE_FAST_TARGET_PCT : battle_core::DODGE_BASE_PCT;
  chance += attackDodgeDelta(action);
  if (chance < 0) chance = 0;
  if (chance > battle_core::DODGE_MAX_PCT) chance = battle_core::DODGE_MAX_PCT;
  return (uint8_t)chance;
}
}  // namespace

uint8_t battleTypeEffectPct(uint8_t attackType, uint8_t defendType1, uint8_t defendType2) {
  return effectPctFor(attackType, defendType1, defendType2);
}

bool canStartWildBattle(bool isEgg, bool sleeping, uint8_t ceremony) {
  return !isEgg && !sleeping && ceremony == 0;
}

uint16_t stepEncounterGoal(uint8_t roll) {
  uint16_t span = STEP_ENCOUNTER_MAX - STEP_ENCOUNTER_MIN;
  return STEP_ENCOUNTER_MIN + (uint16_t)((uint32_t)(roll > 99 ? 99 : roll) * span / 99);
}

bool stepEncounterAdvance(uint16_t &remaining, uint16_t steps) {
  if (steps >= remaining) {
    remaining = 0;
    return true;
  }
  remaining -= steps;
  return false;
}

uint8_t wildLevelFor(uint8_t petLevel, uint8_t luckRoll) {
  int base = (int)(petLevel ? petLevel : 1);
  int delta;
  if (luckRoll < 55) delta = (int)(luckRoll % 3) - 1;       // -1..+1, most common
  else if (luckRoll < 85) delta = -2 - (int)(luckRoll % 3); // -2..-4, fair catch-up fights
  else delta = 2 + (int)(luckRoll % 2);                     // +2..+3, occasional danger
  int level = base + delta;
  if (level < 1) level = 1;
  return level > 100 ? 100 : (uint8_t)level;
}

static bool wildTypePreferred(uint8_t type1, uint8_t type2, uint8_t phase) {
  auto has = [&](uint8_t t) { return type1 == t || type2 == t; };
  switch (phase) {
    case 0: return has(TYPE_GRASS) || has(TYPE_FLYING) || has(TYPE_NORMAL) || has(TYPE_BUG);
    case 2: return has(TYPE_WATER) || has(TYPE_FLYING) || has(TYPE_FIRE);
    case 3: return has(TYPE_GHOST) || has(TYPE_POISON) || has(TYPE_BUG);
    default: return true;
  }
}

uint8_t wildRarityFor(uint8_t roll) {
  if (roll < WILD_RARE_PCT) return R_RARO;
  return roll >= 100 - WILD_LEGENDARY_PCT ? R_LEGENDARIO : R_COMUN;
}

int16_t pickWildSpecies(uint32_t roll, uint8_t phase) {
  int16_t pool[PET_COUNT];
  int count = 0;
  uint8_t targetRarity = wildRarityFor((uint8_t)(roll % 100));

  auto fill = [&](uint8_t rarity, bool prefer) {
    count = 0;
    for (int16_t dex = 1; dex <= PET_COUNT; dex++) {
      const DexEntry &entry = DEX_TBL[dex];
      if (rarityOf(dex) != rarity) continue;
      if (prefer && !wildTypePreferred(entry.type1, entry.type2, phase)) continue;
      pool[count++] = dex;
    }
  };

  fill(targetRarity, targetRarity != R_LEGENDARIO);  // any legendary can turn up at any hour
  if (count == 0) fill(targetRarity, false);
  if (count == 0 && targetRarity != R_COMUN) {
    fill(R_COMUN, true);
    if (count == 0) fill(R_COMUN, false);
  }
  return count > 0 ? pool[(roll / 100) % count] : 1;
}

BattleStats wildBattleStats(int16_t dex, uint8_t level) {
  if (dex < 1 || dex > PET_COUNT) dex = 1;
  const DexEntry &entry = DEX_TBL[dex];
  uint8_t lvl = level ? level : 1;
  BattleStats stats = {};
  stats.hp = 0;
  stats.atk = entry.bAtk + lvl;
  stats.def = entry.bDef + lvl;
  stats.spe = entry.bSpe + lvl;
  stats.level = lvl;
  stats.type1 = entry.type1;
  stats.type2 = entry.type2;
  return stats;
}

BattleRuntime beginBattleRuntime(const BattleStats &player, const BattleStats &enemy) {
  BattleRuntime battle = {};
  battle.player = player;
  battle.enemy = enemy;
  battle.playerMaxHp = turnHpFor(player);
  battle.enemyMaxHp = turnHpFor(enemy);
  battle.playerHp = battle.playerMaxHp;
  battle.enemyHp = battle.enemyMaxHp;
  battle.restUsesLeft = battle_core::REST_USES_PER_BATTLE;
  battle.counterReady = false;
  return battle;
}

BattleTurnResult stepBattle(BattleRuntime &battle, BattleAction action, uint8_t luckRoll) {
  BattleTurnResult turn = {};
  if (finished(battle)) {
    turn.battleEnded = true;
    turn.playerWon = winner(battle);
    return turn;
  }

  uint8_t luck = clampedLuck(luckRoll);
  action = battleUsableAction(battle.player, action);
  const uint8_t playerMove = battleMoveType(battle.player, action);
  const uint8_t enemyMove = enemyMoveType(battle.enemy, battle.player);
  turn.playerMoveType = playerMove;
  turn.enemyMoveType = enemyMove;
  turn.playerTypePct = playerMove == TYPE_NONE ? 100
      : battleTypeEffectPct(playerMove, battle.enemy.type1, battle.enemy.type2);
  turn.enemyTypePct = battleTypeEffectPct(enemyMove, battle.player.type1, battle.player.type2);
  if (action == BATTLE_REST && battle.restUsesLeft == 0) {
    turn.playerRested = true;
    turn.restFailed = true;
    return turn;
  }

  battle.round++;

  if (action == BATTLE_REST) {
    turn.playerRested = true;
    battle.restUsesLeft--;
    uint16_t heal = (uint16_t)((uint32_t)battle.playerMaxHp * battle_core::REST_HEAL_PCT / 100);
    if (heal < battle_core::REST_HEAL_MIN) heal = battle_core::REST_HEAL_MIN;
    uint16_t missing = battle.playerMaxHp - battle.playerHp;
    turn.playerHeal = heal > missing ? missing : heal;
    battle.playerHp += turn.playerHeal;
  } else if (isAttackAction(action)) {
    uint8_t dodgeChance = enemyDodgeChance(battle, action);
    turn.enemyDodged = ((uint16_t)luck + battle.enemy.spe / 2) % 100 < dodgeChance;
    if (!turn.enemyDodged) {
      turn.counterUsed = battle.counterReady;
      turn.playerDamage = cappedTurnDamage(battle.player, battle.enemy, battle.enemyMaxHp,
                                           luck, battle.counterReady, attackPowerPct(action), playerMove);
      battle.counterReady = false;
      applyHit(battle.enemyHp, turn.playerDamage, battle.playerDamageTotal);
    }
  }

  bool enemyActs = battle.enemyHp > 0 && (!turn.enemyDodged || action == BATTLE_ATTACK_HEAVY);
  if (enemyActs) {
    uint16_t enemyHit = cappedTurnDamage(battle.enemy, battle.player, battle.playerMaxHp, 99 - luck, false, 100, enemyMove);
    if (action == BATTLE_DODGE) {
      if (luck < battle_core::DODGE_LUCK_LIMIT) {
        turn.playerDodged = true;
        battle.counterReady = true;
        turn.counterReady = true;
        enemyHit = 0;
      } else {
        enemyHit = enemyHit > battle_core::FAILED_DODGE_DIVISOR - 1 ? enemyHit / battle_core::FAILED_DODGE_DIVISOR : 1;
      }
    } else if (action == BATTLE_ATTACK_QUICK) {
      turn.quickGuard = true;
      enemyHit = (uint16_t)((uint32_t)enemyHit * battle_core::GUARD_QUICK_PCT / 100);
      if (enemyHit == 0) enemyHit = 1;
    } else if (action == BATTLE_ATTACK_HEAVY) {
      turn.heavyRisk = true;
      enemyHit = (uint16_t)((uint32_t)enemyHit * battle_core::GUARD_HEAVY_PCT / 100);
      if (enemyHit == 0) enemyHit = 1;
    } else if (action == BATTLE_REST) {
      turn.playerGuarded = true;
      enemyHit = (uint16_t)((uint32_t)enemyHit * battle_core::GUARD_REST_PCT / 100);
      if (enemyHit == 0) enemyHit = 1;
    }
    if (enemyHit > 0) {
      turn.enemyDamage = enemyHit;
      applyHit(battle.playerHp, turn.enemyDamage, battle.enemyDamageTotal);
    }
  }

  turn.battleEnded = finished(battle);
  turn.playerWon = turn.battleEnded ? winner(battle) : false;
  return turn;
}

BattleResult resolveBattle(const BattleStats &player,
                           const BattleStats &enemy,
                           const BattleOptions &options) {
  BattleResult result = {};
  result.playerHpLeft = hpFor(player);
  result.enemyHpLeft = hpFor(enemy);

  const uint8_t luck = clampedLuck(options.luckRoll);
  const bool playerFirst = player.spe == enemy.spe ? luck >= 50 : player.spe > enemy.spe;
  const uint16_t playerHit = damageFor(player, enemy, luck, player.type1);
  const uint16_t enemyHit = damageFor(enemy, player, 99 - luck, enemy.type1);

  for (uint8_t round = 0; round < MAX_BATTLE_ROUNDS; round++) {
    result.rounds = round + 1;
    if (playerFirst) {
      applyHit(result.enemyHpLeft, playerHit, result.playerDamage);
      if (result.enemyHpLeft == 0) break;
      applyHit(result.playerHpLeft, enemyHit, result.enemyDamage);
      if (result.playerHpLeft == 0) break;
    } else {
      applyHit(result.playerHpLeft, enemyHit, result.enemyDamage);
      if (result.playerHpLeft == 0) break;
      applyHit(result.enemyHpLeft, playerHit, result.playerDamage);
      if (result.enemyHpLeft == 0) break;
    }
  }

  if (result.enemyHpLeft == 0) {
    result.playerWon = true;
  } else if (result.playerHpLeft == 0) {
    result.playerWon = false;
  } else if (result.enemyHpLeft != result.playerHpLeft) {
    result.playerWon = result.enemyHpLeft < result.playerHpLeft;
  } else {
    result.playerWon = playerFirst;
  }

  return result;
}

namespace battle_core {
uint8_t clampLuck(uint8_t luck) { return clampedLuck(luck); }
bool isAttackAction(BattleAction action) { return ::isAttackAction(action); }
uint8_t attackPowerPct(BattleAction action) { return ::attackPowerPct(action); }
uint16_t turnMaxHp(const BattleStats &stats) { return turnHpFor(stats); }
uint16_t turnDamage(const BattleStats &attacker, const BattleStats &defender,
                    uint16_t defenderMaxHp, uint8_t luck, bool counter, uint8_t powerPct,
                    uint8_t moveType) {
  return cappedTurnDamage(attacker, defender, defenderMaxHp, luck, counter, powerPct, moveType);
}
int8_t attackDodgeDelta(BattleAction action) { return ::attackDodgeDelta(action); }
}  // namespace battle_core
