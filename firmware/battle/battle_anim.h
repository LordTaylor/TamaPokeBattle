#pragma once
#include <stdint.h>

// Timeline of the round just played: first the player's blow, then the rival's.
// Shared by wild, league, raid and PvP fights, and the same for every species.
namespace battle_anim {
enum Side : uint8_t { Player, Rival };
enum Clip : uint8_t { Stand, Strike, Flinch };
constexpr uint32_t BLOW_MS = 700, IMPACT_MS = 300;
constexpr int LUNGE_PX = 34, RECOIL_PX = 7, EVADE_PX = 24;

struct Blow {
  bool thrown = false;
  bool lands = false;  // false: the target evaded or blocked it
};
struct Pose {
  Clip clip = Stand;
  uint16_t at = 0;     // progress of the clip, 0..999
  int16_t dx = 0;      // positive: towards the rival
  bool flash = false;
};

struct Round {
  uint32_t started = 0;
  Blow blow[2];

  void begin(Blow player, Blow rival, uint32_t now) {
    blow[Player] = player;
    blow[Rival] = rival;
    started = now;
  }
  uint32_t length() const { return BLOW_MS * (blow[Player].thrown + blow[Rival].thrown); }
  bool active(uint32_t now) const { return now - started < length(); }
  Side striker(uint32_t now) const {
    return blow[Player].thrown && (now - started < BLOW_MS || !blow[Rival].thrown) ? Player : Rival;
  }
  Pose pose(Side side, uint32_t now) const {
    Pose p;
    if (!active(now)) return p;
    const uint32_t t = (now - started) % BLOW_MS;
    const Side by = striker(now);
    if (side == by) {
      p.clip = Strike;
      p.at = (uint16_t)(t * 1000 / BLOW_MS);
      p.dx = (int16_t)(t < IMPACT_MS ? LUNGE_PX * (int)t / (int)IMPACT_MS
                                     : LUNGE_PX * (int)(BLOW_MS - t) / (int)(BLOW_MS - IMPACT_MS));
    } else if (!blow[by].lands) {
      const int half = BLOW_MS / 2, d = (int)t < half ? (int)t : (int)(BLOW_MS - t);
      p.dx = (int16_t)(-EVADE_PX * d / half);
    } else if (t >= IMPACT_MS) {
      const uint32_t since = t - IMPACT_MS;
      p.clip = Flinch;
      p.at = (uint16_t)(since * 1000 / (BLOW_MS - IMPACT_MS));
      p.dx = (int16_t)(since / 60 % 2 ? RECOIL_PX : -RECOIL_PX);
      p.flash = since < 240 && since / 80 % 2 == 0;
    }
    return p;
  }
};
}
