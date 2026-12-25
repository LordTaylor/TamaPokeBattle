#pragma once
#include "dex.h"

// Rarity used for every draw. The generated table lists Ultra Beasts and the paradox
// legendaries as merely rare, which made them a common sight in Alola and Paldea.
// Raid bosses keep reading the table, so boards with different versions still agree.
constexpr bool rareOnlyInTable(int dex) {
  return (dex >= 775 && dex <= 781) || dex == 785 || dex == 787 || dex == 788 ||
         dex == 971 || dex == 972 || dex == 981 || dex == 982;
}
inline uint8_t rarityOf(int dex) {
  // The table keeps East Blue out of eggs; in the wild the seven base characters are rare finds.
  if (eastPet(dex)) return dex < EAST_FIRST + EAST_BASE ? R_RARO : R_EVO;
  if (dex < 1 || dex > DEX_COUNT) return R_EVO;
  return rareOnlyInTable(dex) ? (uint8_t)R_LEGENDARIO : DEX_TBL[dex].rarity;
}
