#pragma once
#include <stdint.h>
#include "battle.h"
#include "dex.h"
#include "rival_scale.h"

// Liga: autorskie wyzwania jednej krainy opisane samymi danymi. Poziom rywala zalezy od gracza,
// wiec nikt nie utknie przez slabszego startera; kolejni liderzy sa tylko troche mocniejsi.
namespace league {

constexpr uint8_t LEADERS = 8, FINAL = LEADERS, CHALLENGES = LEADERS + 1, TEAM_MAX = 4;
constexpr uint8_t REGION = 1;  // Kanto; kolejne krainy dojda po sprawdzeniu pierwszej
constexpr uint8_t HEAL_PCT = 50;  // oddech miedzy stworkami tego samego lidera

struct Challenge {
  const char *name;
  uint8_t type;   // specjalizacja, TYPE_NONE = mieszana
  uint8_t useful; // typ, ktory pomaga: podpowiedz na ekranie
  int8_t level;   // wzgledem poziomu gracza
  uint8_t power;  // najwyzsza sila kazdego stworka w procentach sily gracza
  int16_t team[TEAM_MAX];  // 0 = koniec
};

constexpr Challenge CHALLENGES_KANTO[CHALLENGES] = {
  { "GRANIT", TYPE_ROCK, TYPE_WATER, -4, 66, { 74, 95, 0, 0 } },
  { "NELA", TYPE_WATER, TYPE_GRASS, -3, 96, { 54, 120, 0, 0 } },
  { "ISKRA", TYPE_ELECTRIC, TYPE_GROUND, -3, 97, { 81, 125, 0, 0 } },
  { "LISTEK", TYPE_GRASS, TYPE_FIRE, -2, 93, { 44, 114, 0, 0 } },
  { "OPAR", TYPE_POISON, TYPE_PSYCHIC, -2, 84, { 88, 109, 34, 0 } },
  { "ZARA", TYPE_FIRE, TYPE_WATER, -1, 94, { 58, 78, 126, 0 } },
  { "LUNA", TYPE_PSYCHIC, TYPE_BUG, -1, 70, { 97, 80, 65, 0 } },
  { "MROZEK", TYPE_ICE, TYPE_FIRE, 0, 88, { 124, 87, 131, 0 } },
  { "ORION", TYPE_NONE, TYPE_NONE, 1, 86, { 123, 59, 94, 149 } },
};

inline const Challenge &challenge(uint8_t i) { return CHALLENGES_KANTO[i < CHALLENGES ? i : 0]; }
constexpr uint8_t teamSize(const Challenge &c) {
  uint8_t n = 0;
  while (n < TEAM_MAX && c.team[n]) n++;
  return n;
}
constexpr bool validData() {
  for (const Challenge &c : CHALLENGES_KANTO) {
    if (!teamSize(c)) return false;
    for (int16_t dex : c.team)
      if (dex < 0 || dex > DEX_COUNT) return false;
  }
  return true;
}
static_assert(validData(), "Every challenge needs known creatures");

inline uint8_t levelFor(uint8_t playerLevel, const Challenge &c) {
  const int level = (int)playerLevel + c.level;
  return level < 1 ? 1 : level > 100 ? 100 : (uint8_t)level;
}

inline BattleStats rival(const Challenge &c, uint8_t i, const BattleStats &player) {
  return scaledRival(wildBattleStats(c.team[i < TEAM_MAX ? i : 0], levelFor(player.level, c)), battlePower(player), c.power);
}

// Kolejny stworek lidera: ten sam gracz z tym, co mu zostalo, plus oddech.
inline BattleRuntime nextRound(const BattleRuntime &before, const BattleStats &enemy) {
  BattleRuntime next = beginBattleRuntime(before.player, enemy);
  const uint32_t hp = before.playerHp + (uint32_t)before.playerMaxHp * HEAL_PCT / 100;
  next.playerHp = hp > next.playerMaxHp ? next.playerMaxHp : (uint16_t)hp;
  return next;
}

constexpr uint16_t ALL_BADGES = (1 << LEADERS) - 1;
inline bool unlocked(uint16_t badges, uint8_t i) { return i < LEADERS || (badges & ALL_BADGES) == ALL_BADGES; }

}  // namespace league
