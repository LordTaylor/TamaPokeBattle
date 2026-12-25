#pragma once

#include <stdint.h>

struct BattleStats {
  uint16_t hp;
  uint16_t atk;
  uint16_t def;
  uint16_t spe;
  uint8_t level;
  uint8_t type1 = 0;
  uint8_t type2 = 0;
};

struct BattleOptions {
  // 0..99. Keeps ties and damage variation deterministic in tests.
  uint8_t luckRoll;
};

struct BattleResult {
  bool playerWon;
  uint8_t rounds;
  uint16_t playerDamage;
  uint16_t enemyDamage;
  uint16_t playerHpLeft;
  uint16_t enemyHpLeft;
};

enum BattleAction : uint8_t {
  BATTLE_ATTACK = 0,
  BATTLE_ATTACK_QUICK,
  BATTLE_ATTACK_HEAVY,
  BATTLE_DODGE,
  BATTLE_REST,
  // Type attacks (slot A / B): the move type comes from the species, see battle_moves.h.
  BATTLE_ATTACK_TYPE_A,
  BATTLE_ATTACK_TYPE_B,
};

struct BattleRuntime {
  BattleStats player;
  BattleStats enemy;
  uint16_t playerHp;
  uint16_t enemyHp;
  uint16_t playerMaxHp;
  uint16_t enemyMaxHp;
  uint8_t round;
  uint16_t playerDamageTotal;
  uint16_t enemyDamageTotal;
  uint8_t restUsesLeft;
  bool counterReady;
};

struct BattleTurnResult {
  uint16_t playerDamage;
  uint16_t enemyDamage;
  uint16_t playerHeal;
  bool playerDodged;
  bool enemyDodged;
  bool playerRested;
  bool playerGuarded;
  bool quickGuard;
  bool heavyRisk;
  bool counterReady;
  bool counterUsed;
  bool restFailed;
  bool battleEnded;
  bool playerWon;
  uint8_t playerTypePct;
  uint8_t enemyTypePct;
  uint8_t playerMoveType;  // TYPE_* of the player's attack this turn (0 = no attack)
  uint8_t enemyMoveType;
};

bool canStartWildBattle(bool isEgg, bool sleeping, uint8_t ceremony);

// Step-triggered wild encounters: the pet meets a wild Pokemon every
// STEP_ENCOUNTER_MIN..STEP_ENCOUNTER_MAX walked steps.
constexpr uint16_t STEP_ENCOUNTER_MIN = 300;
constexpr uint16_t STEP_ENCOUNTER_MAX = 900;
uint16_t stepEncounterGoal(uint8_t roll);
// Subtracts walked steps from remaining; returns true once the goal is reached.
bool stepEncounterAdvance(uint16_t &remaining, uint16_t steps);
uint8_t wildLevelFor(uint8_t petLevel, uint8_t luckRoll);
// Share of wild encounters, in percent. The two rarity bands sit at opposite ends of a 0..99 roll.
constexpr uint8_t WILD_RARE_PCT = 25;
constexpr uint8_t WILD_LEGENDARY_PCT = 1;
uint8_t wildRarityFor(uint8_t roll);
int16_t pickWildSpecies(uint32_t roll, uint8_t phase = 1);
BattleStats wildBattleStats(int16_t dex, uint8_t level);
uint8_t battleTypeEffectPct(uint8_t attackType, uint8_t defendType1, uint8_t defendType2);
BattleRuntime beginBattleRuntime(const BattleStats &player, const BattleStats &enemy);
BattleTurnResult stepBattle(BattleRuntime &battle, BattleAction action, uint8_t luckRoll);

BattleResult resolveBattle(const BattleStats &player,
                           const BattleStats &enemy,
                           const BattleOptions &options);
