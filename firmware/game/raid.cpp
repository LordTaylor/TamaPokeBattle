#include "raid.h"
#include "rival_scale.h"

namespace {
constexpr uint8_t BOSS_HP_PCT = 80;    // wspolne zycie; wiecej to juz ponad 20 tur
constexpr uint8_t BOSS_POWER_PCT = 150; // sily sredniego uczestnika
constexpr uint8_t BOSS_LEVEL_BONUS = 2;
constexpr uint8_t TURN_LIMIT = 60;
}

bool Raid::valid(const RaidMember &m) {
  return m.species >= 1 && m.species <= DEX_COUNT && m.level >= 1 && m.level <= 100 &&
         m.atk >= 1 && m.atk <= 999 && m.def >= 1 && m.def <= 999 && m.spe >= 1 && m.spe <= 999;
}

BattleStats Raid::statsOf(const RaidMember &m) {
  BattleStats s = {};
  s.level = m.level;
  s.atk = m.atk;
  s.def = m.def;
  s.spe = m.spe;
  s.type1 = DEX_TBL[m.species].type1;
  s.type2 = DEX_TBL[m.species].type2;
  return s;
}

int16_t Raid::bossFor(uint32_t seed) {
  uint16_t count = 0;
  for (int16_t dex = 1; dex <= DEX_COUNT; dex++) count += DEX_TBL[dex].rarity == R_LEGENDARIO;
  uint16_t left = seed % count;
  for (int16_t dex = 1; dex <= DEX_COUNT; dex++)
    if (DEX_TBL[dex].rarity == R_LEGENDARIO && left-- == 0) return dex;
  return 150;
}

void Raid::begin(const RaidMember &host, const RaidMember &guest, uint32_t seed) {
  v = {};
  v.turn = 1;
  v.boss = bossFor(seed);
  const int level = (host.level + guest.level + 1) / 2 + BOSS_LEVEL_BONUS;
  v.bossLevel = level > 100 ? 100 : (uint8_t)level;
  const uint32_t power = (battlePower(statsOf(host)) + battlePower(statsOf(guest))) / 2;
  const BattleStats boss = scaledRival(wildBattleStats(v.boss, v.bossLevel), power, BOSS_POWER_PCT);
  fight[0] = beginBattleRuntime(statsOf(host), boss);
  fight[1] = beginBattleRuntime(statsOf(guest), boss);
  v.bossMax = v.bossHp = (uint16_t)((uint32_t)fight[0].enemyMaxHp * BOSS_HP_PCT / 100);
  for (int i = 0; i < 2; i++) {
    v.hp[i] = v.max[i] = fight[i].playerMaxHp;
    v.rests[i] = fight[i].restUsesLeft;
  }
}

void Raid::step(BattleAction host, BattleAction guest, uint8_t luckHost, uint8_t luckGuest) {
  if (v.outcome != RAID_RUNNING) return;
  const BattleAction actions[2] = { host, guest };
  const uint8_t luck[2] = { luckHost, luckGuest };
  for (int i = 0; i < 2; i++) {
    v.dealt[i] = v.taken[i] = 0;
    BattleRuntime &f = fight[i];
    if (!f.playerHp || !v.bossHp) continue;
    f.round = 0;            // limit rund silnika dotyczy zwyklej walki; tu pilnuje go TURN_LIMIT
    f.enemyHp = v.bossHp;   // wspolne zycie bossa; f.enemyMaxHp zostaje podstawa limitu obrazen
    const BattleAction action = actions[i] == BATTLE_REST && !f.restUsesLeft ? BATTLE_ATTACK : actions[i];
    const BattleTurnResult r = stepBattle(f, action, luck[i]);
    v.bossHp = f.enemyHp;
    v.dealt[i] = r.playerDamage;
    v.taken[i] = r.enemyDamage;
    v.hp[i] = f.playerHp;
    v.rests[i] = f.restUsesLeft;
  }
  if (!v.bossHp) v.outcome = RAID_WON;
  else if ((!v.hp[0] && !v.hp[1]) || v.turn >= TURN_LIMIT) v.outcome = RAID_LOST;
  v.turn++;
}
