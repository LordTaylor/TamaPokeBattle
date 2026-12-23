#pragma once
#include <stdint.h>
#include "battle.h"
#include "dex.h"

// Rajd: dwoch trenerow przeciw jednemu bossowi, liczony obecnym silnikiem walki. Czysta logika;
// liczy ja tylko gospodarz sesji, gosc pokazuje jego wynik.
#pragma pack(push, 1)
struct RaidMember {
  int16_t species;
  uint8_t level, shiny;
  uint16_t atk, def, spe;
};
struct RaidView {        // caly stan walki: zgubiony albo powtorzony pakiet niczego nie psuje
  uint8_t turn;          // zaczyna sie od 1
  uint8_t outcome;       // RaidOutcome
  int16_t boss;
  uint8_t bossLevel;
  uint16_t bossHp, bossMax;
  uint16_t hp[2], max[2];     // 0 gospodarz, 1 gosc
  uint16_t dealt[2], taken[2];
  uint8_t rests[2];
};
#pragma pack(pop)

enum RaidOutcome : uint8_t { RAID_RUNNING, RAID_WON, RAID_LOST };
constexpr uint8_t RAID_NO_ACTION = 0xFF;

class Raid {
 public:
  void begin(const RaidMember &host, const RaidMember &guest, uint32_t seed);
  void step(BattleAction host, BattleAction guest, uint8_t luckHost, uint8_t luckGuest);
  const RaidView &view() const { return v; }
  static bool valid(const RaidMember &m);
  static BattleStats statsOf(const RaidMember &m);
  static int16_t bossFor(uint32_t seed);

 private:
  BattleRuntime fight[2] = {};
  RaidView v = {};
};
