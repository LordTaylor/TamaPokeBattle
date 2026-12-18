#pragma once

#include <stdint.h>

#include "battle.h"

// Shared building blocks of the turn-based battle rules. PvE (battle.cpp) and
// PvP (pvp_battle.cpp) use the same formulas and constants so both modes stay
// in balance. PvP-only tuning lives in pvp_battle.h.
namespace battle_core {

constexpr uint8_t MAX_TURN_ROUNDS = 20;
constexpr uint8_t REST_USES_PER_BATTLE = 2;
constexpr uint8_t DODGE_LUCK_LIMIT = 85;  // luck below this: dodge succeeds
constexpr uint8_t FAILED_DODGE_DIVISOR = 3;

constexpr uint8_t POWER_QUICK_PCT = 85;
constexpr uint8_t POWER_HEAVY_PCT = 125;
constexpr uint8_t POWER_TYPE_PCT = 110;  // type attacks (slot A / B)
constexpr uint8_t COUNTER_PCT = 150;
constexpr uint8_t TURN_CAP_PCT = 35;  // max share of the target's maxHp per hit

constexpr uint8_t REST_HEAL_PCT = 28;
constexpr uint8_t REST_HEAL_MIN = 6;
constexpr uint8_t GUARD_REST_PCT = 70;    // damage taken while resting
constexpr uint8_t GUARD_QUICK_PCT = 85;   // damage taken after QUICK
constexpr uint8_t GUARD_HEAVY_PCT = 120;  // damage taken after HEAVY

constexpr uint8_t DODGE_BASE_PCT = 10;
constexpr uint8_t DODGE_FAST_TARGET_PCT = 18;  // target spe > attacker spe
constexpr int8_t DODGE_QUICK_DELTA = -9;
constexpr int8_t DODGE_HEAVY_DELTA = 22;
constexpr int8_t DODGE_TYPE_DELTA = 5;
constexpr uint8_t DODGE_MAX_PCT = 45;

uint8_t clampLuck(uint8_t luck);
bool isAttackAction(BattleAction action);
uint8_t attackPowerPct(BattleAction action);
uint16_t turnMaxHp(const BattleStats &stats);
// moveType is the TYPE_* of the attack (battleMoveType), not the attacker's own type.
uint16_t turnDamage(const BattleStats &attacker, const BattleStats &defender,
                    uint16_t defenderMaxHp, uint8_t luck, bool counter, uint8_t powerPct,
                    uint8_t moveType);
// Speed-dodge chance bonus of an attack action (0 for the plain ones).
int8_t attackDodgeDelta(BattleAction action);

}  // namespace battle_core
