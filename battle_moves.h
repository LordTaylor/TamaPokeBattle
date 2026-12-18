#pragma once

#include <stdint.h>

#include "battle.h"

// Move types of the battle actions. The plain attacks (ATTACK / QUICK / HEAVY) are TYPE_NORMAL;
// the two type attacks (slot A / B) use the species' own types, completed by a fixed
// coverage table for single-type species (Ghost gets Dark, or Psychic when it is not a
// physical attacker). Pure logic, shared by PvE and PvP.

constexpr uint8_t BATTLE_TYPE_SLOTS = 2;

// TYPE_* of type attack `slot` (0 = A, 1 = B); TYPE_NONE when the species has no such move.
uint8_t battleTypeMove(const BattleStats &stats, uint8_t slot);
// TYPE_* an action attacks with: TYPE_NORMAL for plain attacks, the slot's type for type attacks,
// TYPE_NONE for DODGE / REST and for a type attack the species does not have.
uint8_t battleMoveType(const BattleStats &stats, BattleAction action);
// Type attack the species does not have becomes the plain ATTACK; everything else is unchanged.
BattleAction battleUsableAction(const BattleStats &stats, BattleAction action);
bool battleIsTypeAttack(BattleAction action);

// Attack types that hit a defender of type1/type2 harder (weak = true) or softer (weak = false)
// than neutral, strongest effect first. Writes TYPE_* values to `out` (room for 18); returns the count.
constexpr uint8_t BATTLE_MATCHUP_MAX = 18;
uint8_t battleMatchups(uint8_t type1, uint8_t type2, bool weak, uint8_t out[BATTLE_MATCHUP_MAX]);
