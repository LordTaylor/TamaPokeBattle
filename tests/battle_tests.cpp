#include <cstring>
#include "regions.h"
#include <cstdlib>
#include <iostream>

#include "battle.h"
#include "rarity.h"
#include "catch_ring.h"
#include "battle_moves.h"
#include "dex.h"

static int failures = 0;

#define EXPECT_TRUE(expr) do { \
  if (!(expr)) { \
    std::cerr << "FEHLER: " << __FILE__ << ":" << __LINE__ << ": " << #expr << "\n"; \
    failures++; \
  } \
} while (0)

#define EXPECT_EQ(actual, expected) do { \
  auto a = (actual); \
  auto e = (expected); \
  if (!(a == e)) { \
    std::cerr << "FEHLER: " << __FILE__ << ":" << __LINE__ << ": " << #actual \
              << " war " << +a << ", erwartet " << +e << "\n"; \
    failures++; \
  } \
} while (0)

static void testStrongerPlayerWins() {
  BattleStats player = { 0, 90, 70, 80, 20 };
  BattleStats enemy = { 0, 45, 35, 40, 18 };

  BattleResult result = resolveBattle(player, enemy, { 60 });

  EXPECT_TRUE(result.playerWon);
  EXPECT_TRUE(result.playerHpLeft > 0);
  EXPECT_EQ(result.enemyHpLeft, 0);
  EXPECT_TRUE(result.playerDamage > result.enemyDamage);
}

static void testStrongerEnemyWins() {
  BattleStats player = { 0, 35, 30, 30, 12 };
  BattleStats enemy = { 0, 95, 75, 80, 20 };

  BattleResult result = resolveBattle(player, enemy, { 40 });

  EXPECT_TRUE(!result.playerWon);
  EXPECT_EQ(result.playerHpLeft, 0);
  EXPECT_TRUE(result.enemyHpLeft > 0);
}

static void testFasterPokemonHitsFirst() {
  BattleStats slowPlayer = { 8, 100, 40, 20, 20 };
  BattleStats fastEnemy = { 8, 100, 40, 90, 20 };

  BattleResult result = resolveBattle(slowPlayer, fastEnemy, { 80 });

  EXPECT_TRUE(!result.playerWon);
  EXPECT_EQ(result.playerHpLeft, 0);
  EXPECT_TRUE(result.enemyHpLeft > 0);
  EXPECT_EQ(result.playerDamage, 0);
}

static void testSpeedTieUsesLuckRoll() {
  BattleStats player = { 8, 100, 40, 50, 20 };
  BattleStats enemy = { 8, 100, 40, 50, 20 };

  BattleResult playerFirst = resolveBattle(player, enemy, { 50 });
  BattleResult enemyFirst = resolveBattle(player, enemy, { 49 });

  EXPECT_TRUE(playerFirst.playerWon);
  EXPECT_TRUE(!enemyFirst.playerWon);
}

static void testMinimumDamagePreventsStall() {
  BattleStats player = { 12, 1, 250, 50, 1 };
  BattleStats enemy = { 12, 1, 250, 40, 1 };

  BattleResult result = resolveBattle(player, enemy, { 60 });

  EXPECT_TRUE(result.playerWon);
  EXPECT_EQ(result.rounds, 12);
  EXPECT_EQ(result.playerDamage, 12);
  EXPECT_EQ(result.enemyDamage, 11);
}

static void testRoundLimitEndsDefensiveCase() {
  BattleStats player = { 1000, 1, 250, 50, 1 };
  BattleStats enemy = { 1000, 1, 250, 40, 1 };

  BattleResult result = resolveBattle(player, enemy, { 60 });

  EXPECT_TRUE(result.playerWon);
  EXPECT_EQ(result.rounds, 50);
  EXPECT_EQ(result.playerDamage, 50);
  EXPECT_EQ(result.enemyDamage, 50);
  EXPECT_EQ(result.playerHpLeft, 950);
  EXPECT_EQ(result.enemyHpLeft, 950);
}

static void testDerivedHpUsesLevelAndDefense() {
  BattleStats stats = { 0, 80, 64, 40, 10 };
  BattleStats weakEnemy = { 1, 1, 1, 1, 1 };

  BattleResult result = resolveBattle(stats, weakEnemy, { 50 });

  EXPECT_EQ(result.playerHpLeft, 80);
}

static void testWildBattleStartGate() {
  EXPECT_TRUE(canStartWildBattle(false, false, 0));
  EXPECT_TRUE(!canStartWildBattle(true, false, 0));
  EXPECT_TRUE(!canStartWildBattle(false, true, 0));
  EXPECT_TRUE(!canStartWildBattle(false, false, 1));
}

static void testStepEncounterGoalStaysInRange() {
  for (int roll = 0; roll < 256; roll++) {
    uint16_t goal = stepEncounterGoal((uint8_t)roll);
    EXPECT_TRUE(goal >= STEP_ENCOUNTER_MIN && goal <= STEP_ENCOUNTER_MAX);
  }
  EXPECT_EQ(stepEncounterGoal(0), STEP_ENCOUNTER_MIN);
  EXPECT_EQ(stepEncounterGoal(99), STEP_ENCOUNTER_MAX);
}

static void testStepEncounterAdvanceCountsDown() {
  uint16_t left = 300;
  EXPECT_TRUE(!stepEncounterAdvance(left, 299));
  EXPECT_EQ(left, 1);
  EXPECT_TRUE(stepEncounterAdvance(left, 1));
  EXPECT_EQ(left, 0);
  left = 10;
  EXPECT_TRUE(stepEncounterAdvance(left, 500));
  EXPECT_EQ(left, 0);
}

static void testWildLevelStaysNearPetLevel() {
  EXPECT_EQ(wildLevelFor(1, 0), 1);
  EXPECT_EQ(wildLevelFor(10, 0), 9);
  EXPECT_EQ(wildLevelFor(10, 1), 10);
  EXPECT_EQ(wildLevelFor(10, 2), 11);
  EXPECT_EQ(wildLevelFor(10, 55), 7);
  EXPECT_EQ(wildLevelFor(10, 56), 6);
  EXPECT_EQ(wildLevelFor(10, 57), 8);
  EXPECT_EQ(wildLevelFor(10, 85), 13);
  EXPECT_EQ(wildLevelFor(10, 86), 12);
}

static bool hasType(const DexEntry &entry, uint8_t type) {
  return entry.type1 == type || entry.type2 == type;
}

static void testWildSpeciesUsesHatchablePoolWithRareLegendaries() {
  int sizes[AREA_COUNT]={}, found[PET_COUNT+1]={};
  const int expected[]={151,100,135,107,143,71,84,85,7,101,10};
  for(int n=0;n<PET_COUNT;++n) {
    ++found[pickWildSpecies(n*100)];
    ++found[pickWildSpecies(n*100+25)];
    ++found[pickWildSpecies(n*100+99)];
  }
  for(int i=1;i<=PET_COUNT;++i) {
    int membership=0;
    for(int r=0;r<AREA_COUNT;++r) if(inRegion(i,r+1)) { ++sizes[r]; ++membership; }
    EXPECT_EQ(membership,1);
    EXPECT_EQ(found[i]>0,rarityOf(i)!=R_EVO);
  }
  for(int r=0;r<AREA_COUNT;++r) {
    EXPECT_EQ(sizes[r],expected[r]);
    for(auto id:regions[r].starters) EXPECT_TRUE(id>=1 && id<=PET_COUNT && wildCatchEligible(id));
  }
  char number[8];
  dexNumber(number,387);
  EXPECT_TRUE(!strcmp(number,"#656"));
  dexNumber(number,PET_COUNT);
  EXPECT_TRUE(!strcmp(number,"EB10"));
  for(int id : {0,-1,PET_COUNT+1}) {
    dexNumber(number,id);
    EXPECT_TRUE(!strcmp(number,"#000") && !inRegion(id,0) && !inRegion(id,AREA_COUNT));
  }
  EXPECT_EQ(NATIONAL_ID[387],656);
  EXPECT_EQ(NATIONAL_ID[396],387);
  int legendary = 0;
  for (uint8_t roll = 0; roll < 100; roll++) {
    int16_t dex = pickWildSpecies(roll);
    EXPECT_TRUE(dex >= 1 && dex <= PET_COUNT);
    EXPECT_EQ(rarityOf(dex), wildRarityFor(roll));
    legendary += rarityOf(dex) == R_LEGENDARIO;
  }
  EXPECT_EQ(legendary, WILD_LEGENDARY_PCT);
}

static void testUltraBeastsAreDrawnAsLegendaries() {
  int moved = 0;
  for (int i = 1; i <= DEX_COUNT; ++i) {
    if (rarityOf(i) == DEX_TBL[i].rarity) continue;
    ++moved;
    EXPECT_EQ(DEX_TBL[i].rarity, R_RARO);
    EXPECT_EQ(rarityOf(i), R_LEGENDARIO);
  }
  EXPECT_EQ(moved, 14);
  EXPECT_TRUE(!strcmp(DEX_TBL[775].name, "NIHILEGO") && !strcmp(DEX_TBL[785].name, "POIPOLE"));
  EXPECT_TRUE(!strcmp(DEX_TBL[788].name, "BLACEPHALON") && !strcmp(DEX_TBL[982].name, "RAGING-BOLT"));
  EXPECT_EQ(rarityOf(0), R_EVO);
  for (int id = EAST_FIRST; id <= PET_COUNT; ++id) EXPECT_EQ(rarityOf(id), id <= 991 ? R_RARO : R_EVO);
  EXPECT_EQ(rarityOf(PET_COUNT + 1), R_EVO);
}

static void testNightWildSpeciesPreferGhostPoisonBug() {
  for (uint8_t roll = 0; roll < 100 - WILD_LEGENDARY_PCT; roll++) {
    int16_t dex = pickWildSpecies(roll, 3);
    EXPECT_TRUE(dex >= 1 && dex <= PET_COUNT);
    const DexEntry &entry = DEX_TBL[dex];
    EXPECT_TRUE(rarityOf(dex) == R_COMUN || rarityOf(dex) == R_RARO);
    EXPECT_TRUE(hasType(entry, TYPE_GHOST) || hasType(entry, TYPE_POISON) ||
                hasType(entry, TYPE_BUG));
  }
}

static void testMorningWildSpeciesPreferGrassFlyingNormalBug() {
  for (uint8_t roll = 0; roll < 100 - WILD_LEGENDARY_PCT; roll++) {
    int16_t dex = pickWildSpecies(roll, 0);
    const DexEntry &entry = DEX_TBL[dex];
    EXPECT_TRUE(hasType(entry, TYPE_GRASS) || hasType(entry, TYPE_FLYING) ||
                hasType(entry, TYPE_NORMAL) || hasType(entry, TYPE_BUG));
  }
}

static void testWildStatsUseDexBaseAndLevel() {
  BattleStats stats = wildBattleStats(4, 7);
  EXPECT_EQ(stats.level, 7);
  EXPECT_EQ(stats.atk, DEX_TBL[4].bAtk + 7);
  EXPECT_EQ(stats.def, DEX_TBL[4].bDef + 7);
  EXPECT_EQ(stats.spe, DEX_TBL[4].bSpe + 7);
  EXPECT_EQ(stats.type1, TYPE_FIRE);
  EXPECT_EQ(stats.type2, TYPE_NONE);
}

static void testBattleRuntimeStartsWithScaledHp() {
  BattleRuntime battle = beginBattleRuntime({ 0, 60, 40, 50, 10 },
                                            { 0, 58, 42, 48, 10 });

  EXPECT_EQ(battle.round, 0);
  EXPECT_EQ(battle.playerMaxHp, 30 + 10 * 5 + 40);
  EXPECT_EQ(battle.enemyMaxHp, 30 + 10 * 5 + 42);
  EXPECT_EQ(battle.playerHp, battle.playerMaxHp);
  EXPECT_EQ(battle.enemyHp, battle.enemyMaxHp);
  EXPECT_EQ(battle.restUsesLeft, 2);
  EXPECT_TRUE(!battle.counterReady);
}

static void testAttackStepsOneRoundAndAvoidsNormalOneHit() {
  BattleRuntime battle = beginBattleRuntime({ 0, 120, 55, 70, 20 },
                                            { 0, 45, 45, 40, 19 });

  BattleTurnResult turn = stepBattle(battle, BATTLE_ATTACK, 50);

  EXPECT_EQ(battle.round, 1);
  EXPECT_TRUE(turn.playerDamage > 0);
  EXPECT_TRUE(battle.enemyHp > 0);
  EXPECT_TRUE(!turn.battleEnded);
}

static void testDodgePreventsEnemyDamageDeterministically() {
  BattleRuntime battle = beginBattleRuntime({ 0, 50, 40, 60, 10 },
                                            { 0, 90, 40, 50, 10 });
  uint16_t before = battle.playerHp;

  BattleTurnResult turn = stepBattle(battle, BATTLE_DODGE, 20);

  EXPECT_TRUE(turn.playerDodged);
  EXPECT_EQ(turn.enemyDamage, 0);
  EXPECT_EQ(battle.playerHp, before);
  EXPECT_TRUE(turn.counterReady);
  EXPECT_TRUE(battle.counterReady);
}

static void testDodgePartialFailureStillMitigatesDamage() {
  BattleStats player = { 0, 50, 40, 60, 10 };
  BattleStats enemy = { 0, 90, 40, 50, 10 };
  BattleRuntime normal = beginBattleRuntime(player, enemy);
  BattleRuntime dodged = beginBattleRuntime(player, enemy);

  BattleTurnResult normalTurn = stepBattle(normal, BATTLE_ATTACK, 95);
  BattleTurnResult dodgeTurn = stepBattle(dodged, BATTLE_DODGE, 95);

  EXPECT_TRUE(!dodgeTurn.playerDodged);
  EXPECT_TRUE(dodgeTurn.enemyDamage > 0);
  EXPECT_TRUE(dodgeTurn.enemyDamage < normalTurn.enemyDamage);
  EXPECT_TRUE(dodgeTurn.enemyDamage <= normalTurn.enemyDamage / 3 + 1);
}

static void testRestHealsOnlyToMaxHpAndConsumesUse() {
  BattleRuntime battle = beginBattleRuntime({ 0, 50, 60, 50, 10 },
                                            { 0, 1, 40, 40, 10 });
  battle.playerHp = battle.playerMaxHp - 3;

  BattleTurnResult turn = stepBattle(battle, BATTLE_REST, 50);

  EXPECT_TRUE(turn.playerRested);
  EXPECT_EQ(turn.playerHeal, 3);
  EXPECT_EQ(battle.restUsesLeft, 1);
  EXPECT_TRUE(battle.playerHp <= battle.playerMaxHp);
  EXPECT_TRUE(battle.playerHp >= battle.playerMaxHp - 1);
}

static void testRestHealsMoreAndGuardsIncomingDamage() {
  BattleStats player = { 0, 50, 60, 50, 10 };
  BattleStats enemy = { 0, 120, 40, 40, 10 };
  BattleRuntime normal = beginBattleRuntime(player, enemy);
  BattleRuntime resting = beginBattleRuntime(player, enemy);
  resting.playerHp = resting.playerMaxHp / 2;

  BattleTurnResult normalTurn = stepBattle(normal, BATTLE_ATTACK, 50);
  BattleTurnResult restTurn = stepBattle(resting, BATTLE_REST, 50);

  EXPECT_TRUE(restTurn.playerRested);
  EXPECT_TRUE(restTurn.playerGuarded);
  EXPECT_TRUE(restTurn.playerHeal >= resting.playerMaxHp / 4);
  EXPECT_TRUE(restTurn.enemyDamage < normalTurn.enemyDamage);
}

static void testRestIsLimitedToTwoUses() {
  BattleRuntime battle = beginBattleRuntime({ 0, 50, 60, 50, 10 },
                                            { 0, 1, 40, 40, 10 });
  battle.playerHp = battle.playerMaxHp / 2;

  BattleTurnResult first = stepBattle(battle, BATTLE_REST, 50);
  battle.playerHp = battle.playerMaxHp / 2;
  BattleTurnResult second = stepBattle(battle, BATTLE_REST, 50);
  battle.playerHp = battle.playerMaxHp / 2;
  BattleTurnResult third = stepBattle(battle, BATTLE_REST, 50);

  EXPECT_TRUE(first.playerHeal > 0);
  EXPECT_TRUE(second.playerHeal > 0);
  EXPECT_TRUE(third.restFailed);
  EXPECT_EQ(third.playerHeal, 0);
  EXPECT_EQ(battle.restUsesLeft, 0);
  EXPECT_EQ(third.enemyDamage, 0);
  EXPECT_EQ(battle.round, 2);
}

static void testCounterBoostsNextAttackDamage() {
  BattleStats player = { 0, 80, 45, 70, 20 };
  BattleStats enemy = { 0, 50, 35, 40, 20 };
  BattleRuntime normal = beginBattleRuntime(player, enemy);
  BattleRuntime counter = beginBattleRuntime(player, enemy);
  counter.counterReady = true;

  BattleTurnResult normalTurn = stepBattle(normal, BATTLE_ATTACK, 50);
  BattleTurnResult counterTurn = stepBattle(counter, BATTLE_ATTACK, 50);

  EXPECT_TRUE(counterTurn.counterUsed);
  EXPECT_TRUE(!counter.counterReady);
  EXPECT_TRUE(counterTurn.playerDamage > normalTurn.playerDamage);
  EXPECT_EQ(counterTurn.playerDamage, (uint16_t)(normalTurn.playerDamage * 3 / 2));
}

static void testQuickAndHeavyAttackDamageTradeoff() {
  BattleStats player = { 0, 90, 45, 70, 20 };
  BattleStats enemy = { 0, 50, 35, 40, 20 };
  BattleRuntime normal = beginBattleRuntime(player, enemy);
  BattleRuntime quick = beginBattleRuntime(player, enemy);
  BattleRuntime heavy = beginBattleRuntime(player, enemy);

  BattleTurnResult normalTurn = stepBattle(normal, BATTLE_ATTACK, 50);
  BattleTurnResult quickTurn = stepBattle(quick, BATTLE_ATTACK_QUICK, 50);
  BattleTurnResult heavyTurn = stepBattle(heavy, BATTLE_ATTACK_HEAVY, 50);

  EXPECT_TRUE(quickTurn.playerDamage < normalTurn.playerDamage);
  EXPECT_TRUE(heavyTurn.playerDamage > normalTurn.playerDamage);
}

static void testHeavyAttackCanBeDodgedWhenQuickWouldHit() {
  BattleStats player = { 0, 90, 45, 70, 20 };
  BattleStats enemy = { 0, 50, 35, 40, 20 };
  BattleRuntime quick = beginBattleRuntime(player, enemy);
  BattleRuntime heavy = beginBattleRuntime(player, enemy);

  BattleTurnResult quickTurn = stepBattle(quick, BATTLE_ATTACK_QUICK, 0);
  BattleTurnResult heavyTurn = stepBattle(heavy, BATTLE_ATTACK_HEAVY, 0);

  EXPECT_TRUE(!quickTurn.enemyDodged);
  EXPECT_TRUE(heavyTurn.enemyDodged);
  EXPECT_TRUE(quickTurn.playerDamage > 0);
  EXPECT_EQ(heavyTurn.playerDamage, 0);
  EXPECT_TRUE(heavyTurn.enemyDamage > 0);
  EXPECT_TRUE(heavyTurn.heavyRisk);
}

static void testQuickAttackReducesIncomingDamageRisk() {
  BattleStats player = { 0, 90, 45, 70, 20 };
  BattleStats enemy = { 0, 100, 35, 40, 20 };
  BattleRuntime normal = beginBattleRuntime(player, enemy);
  BattleRuntime quick = beginBattleRuntime(player, enemy);

  BattleTurnResult normalTurn = stepBattle(normal, BATTLE_ATTACK, 50);
  BattleTurnResult quickTurn = stepBattle(quick, BATTLE_ATTACK_QUICK, 50);

  EXPECT_TRUE(quickTurn.quickGuard);
  EXPECT_TRUE(quickTurn.enemyDamage < normalTurn.enemyDamage);
}

static void testTypeAdvantageLightlyChangesDamage() {
  BattleStats neutral = { 0, 80, 50, 50, 20, TYPE_NORMAL, TYPE_NONE };
  BattleStats fire = { 0, 80, 50, 50, 20, TYPE_FIRE, TYPE_NONE };
  BattleStats grass = { 0, 80, 50, 50, 20, TYPE_GRASS, TYPE_NONE };

  BattleRuntime normalVsGrass = beginBattleRuntime(neutral, grass);
  BattleRuntime fireVsGrass = beginBattleRuntime(fire, grass);
  BattleRuntime grassVsFire = beginBattleRuntime(grass, fire);

  BattleTurnResult neutralTurn = stepBattle(normalVsGrass, BATTLE_ATTACK, 50);
  BattleTurnResult fireTurn = stepBattle(fireVsGrass, BATTLE_ATTACK_TYPE_A, 50);
  BattleTurnResult resistedTurn = stepBattle(grassVsFire, BATTLE_ATTACK_TYPE_A, 50);
  BattleRuntime plainFire = beginBattleRuntime(fire, grass);
  BattleTurnResult plainFireTurn = stepBattle(plainFire, BATTLE_ATTACK, 50);

  EXPECT_TRUE(fireTurn.playerDamage > neutralTurn.playerDamage);
  EXPECT_TRUE(resistedTurn.playerDamage < neutralTurn.playerDamage);
  // The plain attack is Normal-typed: no fire bonus.
  EXPECT_EQ(plainFireTurn.playerMoveType, TYPE_NORMAL);
  EXPECT_EQ(plainFireTurn.playerTypePct, 100);
  EXPECT_EQ(fireTurn.playerMoveType, TYPE_FIRE);
  EXPECT_EQ(fireTurn.playerTypePct, 120);
}

static BattleStats typed(uint8_t t1, uint8_t t2 = TYPE_NONE, uint16_t atk = 80, uint16_t spe = 50) {
  return { 0, atk, 50, spe, 20, t1, t2 };
}

static void testTypeAttacksFollowSpeciesTypes() {
  EXPECT_EQ(battleTypeMove(typed(TYPE_FIRE), 0), TYPE_FIRE);
  EXPECT_EQ(battleTypeMove(typed(TYPE_FIRE), 1), TYPE_NONE);
  EXPECT_EQ(battleTypeMove(typed(TYPE_FIRE, TYPE_FLYING), 0), TYPE_FIRE);
  EXPECT_EQ(battleTypeMove(typed(TYPE_FIRE, TYPE_FLYING), 1), TYPE_FLYING);
  EXPECT_EQ(battleTypeMove(typed(TYPE_WATER), 1), TYPE_ICE);
  EXPECT_EQ(battleTypeMove(typed(TYPE_NORMAL), 0), TYPE_FIGHTING);
  EXPECT_EQ(battleTypeMove(typed(TYPE_NORMAL, TYPE_FLYING), 0), TYPE_FLYING);
  EXPECT_EQ(battleTypeMove(typed(TYPE_FIRE), 2), TYPE_NONE);
}

static void testGhostGetsDarkOrPsychic() {
  EXPECT_EQ(battleTypeMove(typed(TYPE_GHOST, TYPE_NONE, 90, 40), 0), TYPE_GHOST);
  EXPECT_EQ(battleTypeMove(typed(TYPE_GHOST, TYPE_NONE, 90, 40), 1), TYPE_DARK);     // physical
  EXPECT_EQ(battleTypeMove(typed(TYPE_GHOST, TYPE_NONE, 40, 90), 1), TYPE_PSYCHIC);  // not physical
  EXPECT_EQ(battleTypeMove(typed(TYPE_GHOST, TYPE_POISON, 40, 90), 1), TYPE_DARK);   // dual Ghost: always Dark
  EXPECT_EQ(battleTypeMove(typed(TYPE_BUG, TYPE_GHOST, 90, 40), 0), TYPE_GHOST);
  EXPECT_EQ(battleTypeMove(typed(TYPE_BUG, TYPE_GHOST, 90, 40), 1), TYPE_DARK);
}

static void testMissingTypeAttackFallsBackToPlainAttack() {
  BattleStats fire = typed(TYPE_FIRE);
  EXPECT_EQ(battleUsableAction(fire, BATTLE_ATTACK_TYPE_B), BATTLE_ATTACK);
  EXPECT_EQ(battleUsableAction(fire, BATTLE_ATTACK_TYPE_A), BATTLE_ATTACK_TYPE_A);
  EXPECT_EQ(battleUsableAction(fire, BATTLE_REST), BATTLE_REST);
  BattleRuntime battle = beginBattleRuntime(fire, typed(TYPE_GRASS));
  BattleTurnResult turn = stepBattle(battle, BATTLE_ATTACK_TYPE_B, 50);
  EXPECT_EQ(turn.playerMoveType, TYPE_NORMAL);
}

static void testGhostResistsNormalAndFightingAttacks() {
  BattleStats normal = typed(TYPE_NORMAL, TYPE_NONE, 80, 50);
  BattleStats ghost = typed(TYPE_GHOST, TYPE_NONE, 80, 50);
  BattleRuntime plain = beginBattleRuntime(normal, ghost);
  BattleTurnResult plainTurn = stepBattle(plain, BATTLE_ATTACK, 50);
  EXPECT_EQ(plainTurn.playerTypePct, 70);
  BattleRuntime special = beginBattleRuntime(normal, ghost);
  BattleTurnResult specialTurn = stepBattle(special, BATTLE_ATTACK_TYPE_A, 50);  // Fighting
  EXPECT_EQ(specialTurn.playerMoveType, TYPE_FIGHTING);
  EXPECT_EQ(specialTurn.playerTypePct, 70);
  // A Ghost's own Dark attack is not resisted by Ghost (Dark vs Ghost is super effective).
  BattleRuntime dark = beginBattleRuntime(ghost, ghost);
  EXPECT_EQ(stepBattle(dark, BATTLE_ATTACK_TYPE_B, 50).playerTypePct, 120);
}

static void testMatchupsListWeaknessesAndResistances() {
  uint8_t list[BATTLE_MATCHUP_MAX];
  // Fire/Flying: Rock first because it is weak twice over; Ice (weak vs Flying, resisted by Fire) cancels out.
  uint8_t n = battleMatchups(TYPE_FIRE, TYPE_FLYING, true, list);
  EXPECT_EQ(n, 3);
  EXPECT_EQ(battleTypeEffectPct(TYPE_ICE, TYPE_FIRE, TYPE_FLYING), 100);
  EXPECT_EQ(list[0], TYPE_ROCK);
  uint8_t r = battleMatchups(TYPE_FIRE, TYPE_FLYING, false, list);
  EXPECT_TRUE(r >= 4);
  EXPECT_TRUE(battleTypeEffectPct(list[0], TYPE_FIRE, TYPE_FLYING) <= battleTypeEffectPct(list[r - 1], TYPE_FIRE, TYPE_FLYING));
  for (uint8_t i = 0; i < r; i++) EXPECT_TRUE(battleTypeEffectPct(list[i], TYPE_FIRE, TYPE_FLYING) < 100);
}

static void testWildEnemyPicksMostEffectiveMove() {
  BattleRuntime battle = beginBattleRuntime(typed(TYPE_NORMAL), typed(TYPE_FIRE, TYPE_NONE));
  BattleTurnResult vsNormal = stepBattle(battle, BATTLE_ATTACK, 50);
  EXPECT_EQ(vsNormal.enemyMoveType, TYPE_NORMAL);  // Fire is neutral vs Normal: stay plain
  BattleRuntime grass = beginBattleRuntime(typed(TYPE_GRASS), typed(TYPE_FIRE));
  EXPECT_EQ(stepBattle(grass, BATTLE_ATTACK, 50).enemyMoveType, TYPE_FIRE);
}

static void testTypeEffectHelperHandlesDualTypes() {
  EXPECT_EQ(battleTypeEffectPct(TYPE_FIRE, TYPE_GRASS, TYPE_NONE), 120);
  EXPECT_EQ(battleTypeEffectPct(TYPE_GRASS, TYPE_FIRE, TYPE_NONE), 85);
  EXPECT_EQ(battleTypeEffectPct(TYPE_FIRE, TYPE_GRASS, TYPE_ICE), 144);
}

static void testCounterDamageStillUsesTurnCap() {
  BattleRuntime battle = beginBattleRuntime({ 0, 650, 60, 70, 30 },
                                            { 0, 10, 20, 20, 30 });
  battle.counterReady = true;

  BattleTurnResult turn = stepBattle(battle, BATTLE_ATTACK, 50);
  uint16_t cap = (uint16_t)((uint32_t)battle.enemyMaxHp * 35 / 100);
  if (cap < 1) cap = 1;

  EXPECT_TRUE(turn.counterUsed);
  EXPECT_TRUE(turn.playerDamage <= cap);
  EXPECT_TRUE(battle.enemyHp > 0);
}

static void testTurnBattleEndsAtRoundLimitByRemainingHp() {
  BattleRuntime battle = beginBattleRuntime({ 0, 1, 250, 50, 1 },
                                            { 0, 1, 250, 40, 1 });

  BattleTurnResult turn = {};
  for (int i = 0; i < 20; i++) {
    turn = stepBattle(battle, BATTLE_DODGE, 20);
  }

  EXPECT_TRUE(turn.battleEnded);
  EXPECT_TRUE(turn.playerWon);
  EXPECT_EQ(battle.round, 20);
}

static void testCatalogTurns() {
  int dual = 0, moves = 0, turns = 0;
  bool seen[TYPE_FAIRY + 1] = {};
  bool used[TYPE_FAIRY + 1] = {};
  for (int id = 1; id <= DEX_COUNT; ++id) {
    const auto &entry = DEX_TBL[id];
    EXPECT_TRUE(entry.type1 >= TYPE_NORMAL && entry.type1 <= TYPE_FAIRY);
    EXPECT_TRUE(entry.type2 <= TYPE_FAIRY && entry.type2 != entry.type1);
    if (entry.type1 > TYPE_FAIRY || entry.type2 > TYPE_FAIRY) continue;
    seen[entry.type1] = seen[entry.type2] = true;
    if (entry.type2) ++dual;
    BattleStats mine = typed(entry.type1, entry.type2, entry.bAtk, entry.bSpe);
    EXPECT_TRUE(battleTypeMove(mine, 0) != TYPE_NONE);
    for (auto action : {BATTLE_ATTACK, BATTLE_ATTACK_TYPE_A, BATTLE_ATTACK_TYPE_B}) {
      auto type = battleMoveType(mine, action);
      if (!type) continue;
      EXPECT_TRUE(type <= TYPE_FAIRY);
      if (type > TYPE_FAIRY) continue;
      used[type] = true;
      if (action != BATTLE_ATTACK) ++moves;
      for (int foe = 1; foe <= DEX_COUNT; ++foe) {
        const auto &d = DEX_TBL[foe];
        auto run = beginBattleRuntime(mine, typed(d.type1, d.type2));
        auto turn = stepBattle(run, action, 50);
        EXPECT_EQ(turn.playerMoveType, type);
        EXPECT_EQ(turn.playerTypePct, battleTypeEffectPct(type, d.type1, d.type2));
        ++turns;
      }
    }
  }
  for (int i = TYPE_NORMAL; i <= TYPE_FAIRY; ++i) EXPECT_TRUE(seen[i] && used[i]);
  std::cout << DEX_COUNT << " species, " << dual << " dual, " << moves
            << " type moves, " << turns << " turns\n";
}

int main() {
  testCatalogTurns();
  testStrongerPlayerWins();
  testStrongerEnemyWins();
  testFasterPokemonHitsFirst();
  testSpeedTieUsesLuckRoll();
  testMinimumDamagePreventsStall();
  testRoundLimitEndsDefensiveCase();
  testDerivedHpUsesLevelAndDefense();
  testWildBattleStartGate();
  testStepEncounterGoalStaysInRange();
  testStepEncounterAdvanceCountsDown();
  testWildLevelStaysNearPetLevel();
  testWildSpeciesUsesHatchablePoolWithRareLegendaries();
  testUltraBeastsAreDrawnAsLegendaries();
  testNightWildSpeciesPreferGhostPoisonBug();
  testMorningWildSpeciesPreferGrassFlyingNormalBug();
  testWildStatsUseDexBaseAndLevel();
  testBattleRuntimeStartsWithScaledHp();
  testAttackStepsOneRoundAndAvoidsNormalOneHit();
  testDodgePreventsEnemyDamageDeterministically();
  testDodgePartialFailureStillMitigatesDamage();
  testRestHealsOnlyToMaxHpAndConsumesUse();
  testRestHealsMoreAndGuardsIncomingDamage();
  testRestIsLimitedToTwoUses();
  testCounterBoostsNextAttackDamage();
  testQuickAndHeavyAttackDamageTradeoff();
  testHeavyAttackCanBeDodgedWhenQuickWouldHit();
  testQuickAttackReducesIncomingDamageRisk();
  testTypeAdvantageLightlyChangesDamage();
  testTypeEffectHelperHandlesDualTypes();
  testTypeAttacksFollowSpeciesTypes();
  testGhostGetsDarkOrPsychic();
  testMissingTypeAttackFallsBackToPlainAttack();
  testGhostResistsNormalAndFightingAttacks();
  testMatchupsListWeaknessesAndResistances();
  testWildEnemyPicksMostEffectiveMove();
  testCounterDamageStillUsesTurnCap();
  testTurnBattleEndsAtRoundLimitByRemainingHp();

  if (failures) {
    std::cerr << failures << " Testfehler\n";
    return EXIT_FAILURE;
  }

  std::cout << "Alle battle.cpp-Tests bestanden\n";
  return EXIT_SUCCESS;
}
