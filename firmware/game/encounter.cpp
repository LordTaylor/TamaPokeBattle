#include "encounter.h"
#include <initializer_list>
#include "battle.h"
#include "catch_ring.h"

namespace encounter {

namespace {
constexpr uint8_t CHAIN_PCT = 35;      // jak czesto wraca gatunek serii
constexpr uint8_t WEIGHT_BASE = 2;     // premie sumuja sie, wiec pozostale gatunki zawsze maja swoj udzial
constexpr uint8_t WEIGHT_PHASE = 2, WEIGHT_WEATHER = 2;

bool phaseLikes(uint8_t phase, uint8_t a, uint8_t b) {
  const auto has = [&](uint8_t t) { return a == t || b == t; };
  switch (phase) {
    case 0: return has(TYPE_GRASS) || has(TYPE_FLYING) || has(TYPE_NORMAL) || has(TYPE_BUG);
    case 2: return has(TYPE_WATER) || has(TYPE_FLYING) || has(TYPE_FIRE);
    case 3: return has(TYPE_GHOST) || has(TYPE_POISON) || has(TYPE_BUG) || has(TYPE_DARK);
    default: return false;
  }
}

uint8_t weightOf(const Context &c, const DexEntry &d) {
  uint8_t w = WEIGHT_BASE;
  if (phaseLikes(c.phase, d.type1, d.type2)) w += WEIGHT_PHASE;
  if (weatherLikes(c.weather, d.type1, d.type2)) w += WEIGHT_WEATHER;
  return w;
}

int16_t pickWeighted(const Context &c, const Habitat &home, uint8_t rarity, uint32_t roll) {
  uint32_t total = 0;
  for (int16_t dex = 1; dex <= PET_COUNT; dex++)
    if (rarityOf(dex) == rarity && home.has(dex)) total += weightOf(c, DEX_TBL[dex]);
  if (!total) return 0;
  uint32_t left = roll % total;
  for (int16_t dex = 1; dex <= PET_COUNT; dex++) {
    if (rarityOf(dex) != rarity || !home.has(dex)) continue;
    const uint8_t w = weightOf(c, DEX_TBL[dex]);
    if (left < w) return dex;
    left -= w;
  }
  return 0;
}
}  // namespace

Weather weatherAt(uint32_t epoch, uint8_t region) {
  uint32_t h = (epoch / 21600UL) * 2654435761UL ^ (region + 1) * 40503UL;
  h ^= h >> 15;
  h *= 2246822519UL;
  h ^= h >> 13;
  const uint8_t roll = h % 100;
  return roll < 40 ? CLEAR : roll < 62 ? SUN : roll < 84 ? RAIN : WIND;
}

bool weatherLikes(Weather w, uint8_t a, uint8_t b) {
  const auto has = [&](uint8_t t) { return a == t || b == t; };
  switch (w) {
    case SUN: return has(TYPE_FIRE) || has(TYPE_GRASS) || has(TYPE_GROUND);
    case RAIN: return has(TYPE_WATER) || has(TYPE_ELECTRIC) || has(TYPE_BUG);
    case WIND: return has(TYPE_FLYING) || has(TYPE_DRAGON) || has(TYPE_PSYCHIC);
    default: return false;
  }
}

Habitat::Habitat(uint8_t region) {
  for (int16_t dex = 1; dex <= PET_COUNT; dex++)
    if (inRegion(dex, region)) mark(dex);
  if (region < 1 || region > AREA_COUNT) return;
  for (int16_t starter : regions[region - 1].starters) mark(starter);
  for (int pass = 0; pass < 2; pass++)  // najdluzszy lancuch ma trzy formy
    for (uint16_t i = 0; i < EVOLUTION_RULE_COUNT; i++)
      if (has((int16_t)EVOLUTION_RULES[i].to)) mark((int16_t)EVOLUTION_RULES[i].from);
}

int16_t pick(const Context &c, uint32_t speciesRoll, uint8_t rarityRoll, uint8_t chainRoll) {
  const bool everywhere = c.region < 1 || c.region > AREA_COUNT;
  // Seria nie sciaga legend: inaczej po pierwszej wracalyby co trzecie spotkanie
  if (c.chain && wildCatchEligible(c.chain) && rarityOf(c.chain) != R_LEGENDARIO && chainRoll < CHAIN_PCT &&
      (everywhere || Habitat(c.region).has(c.chain))) return c.chain;
  if (everywhere) return pickWildSpecies(speciesRoll * 100UL + rarityRoll, c.phase);
  const Habitat home(c.region);
  const uint8_t wanted = wildRarityFor(rarityRoll);
  int16_t dex = pickWeighted(c, home, wanted, speciesRoll);
  if (!dex) dex = pickWeighted(c, home, wanted == R_COMUN ? R_RARO : R_COMUN, speciesRoll);
  if (!dex) dex = pickWeighted(c, home, R_RARO, speciesRoll);  // East Blue has neither commons nor legends
  return dex ? dex : pickWildSpecies(speciesRoll * 100UL + rarityRoll, c.phase);
}

void samples(uint8_t region, int16_t (&out)[3]) {
  const Habitat home(region);
  int n = 0;
  if (region >= 1 && region <= AREA_COUNT) {
    for (int16_t s : regions[region - 1].starters) out[n++] = s;
    return;
  }
  for (int16_t dex : { 25, 133, 143 }) out[n++] = dex;
}

int16_t pickEgg(uint8_t region, uint8_t tier, uint32_t speciesRoll, uint8_t rarityRoll) {
  static const uint8_t RARE[3] = { 15, 45, 60 }, LEGENDARY[3] = { 0, 1, 2 };
  if (tier > 2) tier = 2;
  Context c;
  c.region = region;
  const Habitat home(region);
  const uint8_t wanted = rarityRoll < LEGENDARY[tier] ? R_LEGENDARIO
                         : rarityRoll < LEGENDARY[tier] + RARE[tier] ? R_RARO : R_COMUN;
  for (uint8_t rarity : { wanted, (uint8_t)R_COMUN, (uint8_t)R_RARO }) {
    const int16_t dex = pickWeighted(c, home, rarity, speciesRoll);
    if (dex) return dex;
  }
  return 1;
}

}  // namespace encounter
