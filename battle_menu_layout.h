#pragma once

#include <stdint.h>

#include "battle.h"
#include "battle_moves.h"

// Row of alternative attacks above the main ATTACK / DODGE / REST buttons: QUICK, HEAVY and one
// button per type attack the species has. Shared by the PvE and the PvP battle screen.
// The row sits at y 300..346 of the round 466 px display, so every layout stays inside x 40..426.
struct BattleAltButton {
  int16_t x;
  int16_t w;
  BattleAction action;
};

constexpr uint8_t BATTLE_ALT_MAX = 4;

// Fills `out` left to right and returns the number of buttons (2..4).
inline uint8_t battleAltLayout(const BattleStats &stats, BattleAltButton out[BATTLE_ALT_MAX]) {
  BattleAction actions[BATTLE_ALT_MAX] = { BATTLE_ATTACK_QUICK, BATTLE_ATTACK_HEAVY, BATTLE_ATTACK, BATTLE_ATTACK };
  uint8_t n = 2;
  if (battleMoveType(stats, BATTLE_ATTACK_TYPE_A) != 0) actions[n++] = BATTLE_ATTACK_TYPE_A;
  if (battleMoveType(stats, BATTLE_ATTACK_TYPE_B) != 0) actions[n++] = BATTLE_ATTACK_TYPE_B;
  const int16_t width = n == 2 ? 150 : (n == 3 ? 118 : 92);
  const int16_t gap = n == 2 ? 18 : 6;
  const int16_t total = (int16_t)(n * width + (n - 1) * gap);
  const int16_t left = (int16_t)((466 - total) / 2);
  for (uint8_t i = 0; i < n; i++) {
    out[i].x = (int16_t)(left + i * (width + gap));
    out[i].w = width;
    out[i].action = actions[i];
  }
  return n;
}

// PvE keeps the extra row active between turns. Leave the gaps inert.
constexpr int BATTLE_EXTRA_Y = 304;
constexpr int BATTLE_EXTRA_H = 46;
inline bool battleExtraTap(const BattleStats &stats, int x, int y, BattleAction &action) {
  if (y < BATTLE_EXTRA_Y || y >= BATTLE_EXTRA_Y + BATTLE_EXTRA_H) return false;
  BattleAltButton row[BATTLE_ALT_MAX];
  const uint8_t count = battleAltLayout(stats, row);
  for (uint8_t i = 0; i < count; ++i) {
    if (x >= row[i].x && x < row[i].x + row[i].w) {
      action = row[i].action;
      return true;
    }
  }
  return false;
}
