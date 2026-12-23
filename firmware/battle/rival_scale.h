#pragma once
#include "battle.h"

// Rywal ligi i boss rajdu nie moze byc sciana dla slabszego stworka: same formy koncowe maja na niskim
// poziomie kilka razy wieksze statystyki. Suma statystyk rywala nie przekracza podanej czesci sily gracza,
// a proporcje gatunku zostaja. Slabszego rywala nie wzmacniamy, wiec trening nadal sie oplaca.
inline uint32_t battlePower(const BattleStats &s) { return (uint32_t)s.atk + s.def + s.spe; }

inline BattleStats scaledRival(BattleStats rival, uint32_t playerPower, uint8_t pct) {
  const uint32_t power = battlePower(rival), limit = playerPower * pct / 100;
  if (!power || power <= limit) return rival;
  const auto fit = [&](uint16_t v) { const uint32_t n = v * limit / power; return (uint16_t)(n ? n : 1); };
  rival.atk = fit(rival.atk);
  rival.def = fit(rival.def);
  rival.spe = fit(rival.spe);
  return rival;
}
