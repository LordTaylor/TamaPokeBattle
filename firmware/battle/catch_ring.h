#pragma once
#include "rarity.h"

// The wild encounter generator draws from these pools only; evolved forms stay out.
inline bool wildCatchEligible(int dex) {
  if (dex<1 || dex>DEX_COUNT) return false;
  auto rarity=rarityOf(dex);
  return rarity==R_COMUN || rarity==R_RARO || rarity==R_LEGENDARIO;
}

struct CatchRing {
  enum Result { Waiting, Hit, Miss, Timeout };
  static constexpr int center=104, swing=44;
  static constexpr uint32_t guardMs=400, durationMs=4000;
  uint32_t start=0;
  int halfWidth=0;
  uint8_t bonus=0;
  bool active=false, shownInside=false;

  bool begin(int dex,uint8_t stepBonus,uint32_t now,uint8_t ballWidth=0) {
    if (active || !wildCatchEligible(dex)) return false;
    start=now;
    halfWidth=(rarityOf(dex)==R_LEGENDARIO?8:rarityOf(dex)==R_RARO?10:16)+(ballWidth>12?12:ballWidth);
    bonus=stepBonus>7?7:stepBonus;
    active=true;
    shownInside=false;
    return true;
  }
  // One outward and one inward pass. Steps slow the ring by reducing the
  // excursion, so the two crossings stay at 1 s and 3 s even with a bonus.
  int radiusAt(uint32_t now) const {
    uint32_t elapsed=now-start;
    if (elapsed>durationMs) elapsed=durationMs;
    int phase=(int)(elapsed<=2000 ? elapsed : durationMs-elapsed)-1000;
    int distance=(phase<0?-phase:phase)*swing;
    int divisor=10*(100+bonus);
    int delta=(distance+divisor/2)/divisor;
    return center+(phase<0?-delta:delta);
  }
  bool inside(int radius) const {
    return radius>=center-halfWidth && radius<=center+halfWidth;
  }
  // Score the frame the player actually saw. A press never resolves a second time.
  Result poll(uint32_t now,bool pressed) {
    if (!active) return Waiting;
    if (now-start>=durationMs) { active=false; return Timeout; }
    if (!pressed || now-start<guardMs) return Waiting;
    active=false;
    return shownInside?Hit:Miss;
  }
};
