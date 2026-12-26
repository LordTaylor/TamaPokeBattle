#include <cstring>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

#include "pet.h"
#include "snacks.h"
#include "catch_ring.h"
#include "species_chirp.h"
#include "time_utils.h"
#include "dayphase.h"
#include "thumb_format.h"
#include "pvp_validator.h"

uint32_t gMockMillis = 0;
SerialMock Serial;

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

// dostep testowy do prywatnego prefs (friend w Pet)
struct PetTestAccess {
  static Preferences &prefs(Pet &p) { return p.prefs; }
  static void save(Pet &p) { p.save(); }
  static void hatch(Pet &p, int16_t dex) { p.eggTarget = dex; p.hatch(); }
};

static Pet hatchedPet(int16_t dex) {
  Pet pet;
  pet.chooseStarter(dex);
  pet.eggTap();
  pet.eggTap();
  pet.eggTap();
  return pet;
}

static void testEggHatchesChosenStarter() {
  Pet pet = hatchedPet(4);

  EXPECT_TRUE(!pet.isEgg());
  EXPECT_EQ(pet.speciesId, 4);
  EXPECT_TRUE(pet.isRegistered(4));
  EXPECT_EQ(pet.registeredCount(), 1);
}

static void testStarterPickerStopsTime() {
  gMockMillis = 0;
  Pet pet;
  pet.begin();
  pet.syncClock(1767225600UL);
  EXPECT_TRUE(pet.awaitingStarter());
  pet.update(14UL * 60 * PET_TICK_MS);
  EXPECT_TRUE(pet.isEgg());
  EXPECT_EQ(pet.ageMinutes, 0u);

  Pet later;  // powered off for 14 hours
  PetTestAccess::prefs(later) = PetTestAccess::prefs(pet);
  later.begin();
  later.syncClock(1767225600UL + 14UL * 3600);
  EXPECT_TRUE(later.isEgg() && later.awaitingStarter());
  EXPECT_EQ(later.ageMinutes, 0u);
  EXPECT_EQ(later.registeredCount(), 0);

  later.chooseStarter(252);
  later.syncClock(1767225600UL + 15UL * 3600);  // time runs again after the choice
  EXPECT_EQ(later.speciesId, 252);
}

static void testChoiceReplacesCreatureHatchedBehindPicker() {
  for (int16_t pick : { 252, 25, EAST_FIRST }) {
    Pet old;
    old.begin();
    PetTestAccess::hatch(old, 25);
    old.ageMinutes = 14UL * MINUTES_PER_LEVEL;
    PetTestAccess::save(old);

    Pet pet;
    PetTestAccess::prefs(pet) = PetTestAccess::prefs(old);
    pet.begin();
    EXPECT_TRUE(pet.awaitingStarter() && !pet.isEgg());
    if (pick >= EAST_FIRST) {
      EXPECT_TRUE(pet.chooseEastStarter(pick));
    } else {
      pet.chooseStarter(pick);
      EXPECT_TRUE(pet.isEgg());
      EXPECT_EQ(pet.registeredCount(), 0);
      pet.eggTap(); pet.eggTap(); pet.eggTap();
    }
    EXPECT_TRUE(!pet.awaitingStarter());
    EXPECT_EQ(pet.speciesId, pick);
    EXPECT_EQ(pet.level(), 1);
    EXPECT_EQ(pet.isRegistered(25), pick == 25);
  }
}

static void testPowerCutDuringStarterChoice() {
  for (int16_t pick : { 252, EAST_FIRST }) {
    bool finished = false;
    for (int cut = 0; !finished; cut++) {
      Pet pet;
      pet.begin();
      PetTestAccess::hatch(pet, 25);
      pet.ageMinutes = 14UL * MINUTES_PER_LEVEL;
      PetTestAccess::save(pet);
      auto choose = [pick](Pet &p) {
        if (pick >= EAST_FIRST) p.chooseEastStarter(pick);
        else p.chooseStarter(pick);
      };
      PetTestAccess::prefs(pet).crashAfter = cut;
      try { choose(pet); finished = true; } catch (const PowerLoss &) {}
      PetTestAccess::prefs(pet).crashAfter = -1;

      Pet after;
      PetTestAccess::prefs(after) = PetTestAccess::prefs(pet);
      after.begin();
      if (after.awaitingStarter()) choose(after);  // the picker asks again
      if (after.isEgg()) { after.eggTap(); after.eggTap(); after.eggTap(); }
      EXPECT_EQ(after.speciesId, pick);
      EXPECT_EQ(after.level(), 1);
    }
  }
}

static void testCaughtShinyStaysAfterUnchosenHatch() {
  Pet pet;
  pet.begin();
  pet.registerCaught(133, true);
  PetTestAccess::hatch(pet, 133);
  pet.chooseStarter(252);
  EXPECT_TRUE(pet.isCaught(133) && pet.isShinyRegistered(133));
  EXPECT_TRUE(!pet.isRegistered(133));
}

static void testBattleStatsUseBaseGenesLevelAndTraining() {
  Pet pet = hatchedPet(4);
  pet.ageMinutes = 15 * MINUTES_PER_LEVEL;
  pet.geneAtk = 110;
  pet.geneDef = 90;
  pet.geneSpe = 100;
  pet.trAtk = 7;
  pet.trDef = 3;
  pet.trSpe = 11;

  EXPECT_EQ(pet.level(), 16);
  EXPECT_EQ(pet.atkStat(), 52 * 110 / 100 + 16 + 7);
  EXPECT_EQ(pet.defStat(), 43 * 90 / 100 + 16 + 3);
  EXPECT_EQ(pet.speStat(), 65 + 16 + 11);
}

static void testEvolutionRequiresLevelAndHealthyStats() {
  Pet pet = hatchedPet(4);
  pet.ageMinutes = 15 * MINUTES_PER_LEVEL;
  pet.fullness = 39;

  // Drei von vier Werten ueber 40 reichen jetzt aus.
  EXPECT_TRUE(pet.canEvolveNow());
  EXPECT_TRUE(pet.wantEvolveButton());

  pet.joy = 39;
  EXPECT_TRUE(!pet.canEvolveNow());

  pet.fullness = 40;
  pet.joy = 41;
  EXPECT_TRUE(pet.canEvolveNow());
  EXPECT_TRUE(pet.wantEvolveButton());

  pet.evolve();
  EXPECT_EQ(pet.prevSpeciesId, 4);
  EXPECT_EQ(pet.speciesId, 5);
  EXPECT_TRUE(pet.isRegistered(5));
}

static void testEvolveOfferStaysWhenStatsDipAndIsAskedOnce() {
  Pet pet = hatchedPet(56);  // Menki
  pet.fullness = pet.joy = pet.energy = pet.hygiene = 80;
  pet.ageMinutes = 26 * MINUTES_PER_LEVEL;  // Lv.27
  EXPECT_TRUE(!pet.evolutionUnlocked());
  EXPECT_TRUE(!pet.wantEvolveButton());

  pet.ageMinutes = 27 * MINUTES_PER_LEVEL;  // Lv.28
  pet.joy = 10;
  pet.energy = 10;
  EXPECT_TRUE(pet.evolutionUnlocked());
  EXPECT_TRUE(!pet.wantEvolveButton());  // not possible yet: only the small button
  EXPECT_TRUE(pet.wantSmallEvolveButton());
  EXPECT_TRUE(!pet.canEvolveNow());
  pet.joy = pet.energy = 80;
  EXPECT_TRUE(pet.wantEvolveButton());
  EXPECT_TRUE(!pet.wantSmallEvolveButton());

  pet.declineEvolve();
  EXPECT_TRUE(!pet.wantEvolveButton());
  pet.resetEvolutionDeferral();
  EXPECT_TRUE(pet.wantEvolveButton());
  pet.declineEvolve();
  pet.ageMinutes = 28 * MINUTES_PER_LEVEL;  // Lv.29
  pet.joy = 80;
  pet.energy = 80;
  EXPECT_TRUE(!pet.wantEvolveButton());  // no second big question
  EXPECT_TRUE(pet.wantSmallEvolveButton());
  EXPECT_TRUE(pet.canEvolveNow());

  pet.ageMinutes = 99UL * MINUTES_PER_LEVEL;  // Lv.100
  EXPECT_TRUE(!pet.wantEvolveButton());
  pet.declineEvolve();
  pet.ageMinutes += 3 * 1440;
  EXPECT_TRUE(!pet.wantEvolveButton());
  EXPECT_TRUE(pet.wantSmallEvolveButton());
  pet.sleeping = true;
  EXPECT_TRUE(!pet.wantSmallEvolveButton());
}

static void testDeclinedEvolutionSurvivesSwapAndEndsWithTheForm() {
  Pet pet = hatchedPet(4);
  pet.fullness = pet.joy = pet.energy = pet.hygiene = 80;
  pet.ageMinutes = 15 * MINUTES_PER_LEVEL;  // Lv.16
  EXPECT_TRUE(!pet.wantSmallEvolveButton());
  EXPECT_TRUE(!(pet.snapshot().flags & SLOT_FLAG_KEEP_FORM));
  pet.declineEvolve();

  const PetSlot slot = pet.snapshot();
  EXPECT_TRUE(slot.flags & SLOT_FLAG_KEEP_FORM);
  EXPECT_TRUE(pet.restore(makeFreshSlot(7, false, true, 99, 5, 6, 7)));
  EXPECT_TRUE(!pet.evolutionDeclined());
  EXPECT_TRUE(pet.restore(slot));
  EXPECT_TRUE(!pet.wantEvolveButton());
  EXPECT_TRUE(pet.wantSmallEvolveButton());

  pet.evolveTo(5);
  EXPECT_EQ(pet.speciesId, 5);
  EXPECT_TRUE(!pet.evolutionDeclined());
  pet.ageMinutes = 35 * MINUTES_PER_LEVEL;  // Lv.36
  EXPECT_TRUE(pet.wantEvolveButton());
  EXPECT_TRUE(!pet.wantSmallEvolveButton());

  // Older firmware kept the level of the refusal after evolving.
  EXPECT_TRUE(pet.restore(slot));
  pet.speciesId = 5;
  pet.ageMinutes = 35 * MINUTES_PER_LEVEL;
  EXPECT_TRUE(pet.wantEvolveButton());
  EXPECT_TRUE(!pet.wantSmallEvolveButton());
}

static void testGolbatShowsEvolveCtaWithoutBond() {
  Pet pet = hatchedPet(42);  // Golbat -> Crobat via bond
  pet.fullness = pet.joy = pet.energy = pet.hygiene = 80;
  pet.bond = 10;
  pet.ageMinutes = 99UL * MINUTES_PER_LEVEL;  // Lv.100

  EXPECT_TRUE(pet.hasEvolutionPath(42));
  EXPECT_TRUE(pet.evolutionLevelReached());
  EXPECT_TRUE(!pet.wantEvolveButton());
  EXPECT_TRUE(pet.wantSmallEvolveButton());
  EXPECT_TRUE(pet.evolutionNeedsMoreBond());
  EXPECT_TRUE(!pet.evolutionUnlocked());
  EXPECT_TRUE(!pet.canEvolveNow());
  EXPECT_TRUE(!pet.canFarewellNow());

  pet.bond = 50;
  EXPECT_TRUE(!pet.evolutionNeedsMoreBond());
  EXPECT_TRUE(pet.evolutionUnlocked());
  EXPECT_TRUE(pet.canEvolveNow());
  EXPECT_TRUE(pet.wantEvolveButton());
}

static void testCareMistakeDelaysEvolution() {
  Pet pet = hatchedPet(4);
  pet.ageMinutes = 15 * MINUTES_PER_LEVEL;
  pet.careMistakes = 1;

  EXPECT_TRUE(!pet.canEvolveNow());

  pet.ageMinutes = 16 * MINUTES_PER_LEVEL;
  EXPECT_TRUE(pet.canEvolveNow());
}

static void testTrainingRewardsClampAndAffectNeeds() {
  Pet pet = hatchedPet(7);
  pet.trAtk = 95;
  pet.energy = 50;
  pet.fullness = 50;
  pet.weight = 30;

  uint8_t gain = pet.trainStrength(100);

  EXPECT_EQ(gain, 18);
  EXPECT_EQ(pet.trAtk, 100);
  EXPECT_EQ(pet.energy, 38);
  EXPECT_EQ(pet.fullness, 45);
  EXPECT_EQ(pet.weight, 0);
}

static void testCatchRewardTrainsSpeedAndRecord() {
  Pet pet = hatchedPet(7);
  pet.trSpe = 98;
  pet.energy = 20;
  pet.fullness = 9;
  pet.catchHi = 12;

  uint8_t gain = pet.applyCatchResult(18);

  EXPECT_EQ(gain, 6);
  EXPECT_EQ(pet.trSpe, 100);
  EXPECT_EQ(pet.catchHi, 18);
  EXPECT_TRUE(pet.energy >= 5);
  EXPECT_TRUE(pet.fullness >= 5);

  pet.applyCatchResult(5);
  EXPECT_EQ(pet.catchHi, 18);
}

static void testMemoRewardTrainsDefenseAndRecord() {
  Pet pet = hatchedPet(1);
  pet.trDef = 99;
  pet.energy = 12;
  pet.fullness = 7;
  pet.memoHi = 4;
  pet.bond = 1;

  uint8_t gain = pet.applyMemoResult(9);

  EXPECT_EQ(gain, 4);
  EXPECT_EQ(pet.trDef, 100);
  EXPECT_EQ(pet.memoHi, 9);
  EXPECT_TRUE(pet.energy >= 5);
  EXPECT_TRUE(pet.fullness >= 5);
  EXPECT_TRUE(pet.bond >= 3);

  pet.applyMemoResult(3);
  EXPECT_EQ(pet.memoHi, 9);
}

static void testRaceRewardStaysModestAndKeepsRecord() {
  Pet pet = hatchedPet(7);
  PetTestAccess::prefs(pet).putBool("init", true);
  pet.trSpe = 40;
  pet.joy = 30;
  pet.energy = 80;
  pet.weight = 50;
  EXPECT_EQ(pet.applyRaceResult(500, pet.runEndlessHi), 6);
  EXPECT_EQ(pet.trSpe, 46);
  EXPECT_EQ(pet.joy, 65);
  EXPECT_EQ(pet.energy, 64);
  EXPECT_EQ(pet.weight, 20);
  EXPECT_EQ(pet.runEndlessHi, 500);
  pet.applyRaceResult(20, pet.runEndlessHi);
  EXPECT_EQ(pet.runEndlessHi, 500);
  EXPECT_EQ(pet.gameHi, 0);
  pet.applyRaceResult(33, pet.boatHi);
  pet.applyRaceResult(44, pet.boatEndlessHi);
  Pet loaded;
  PetTestAccess::prefs(loaded) = PetTestAccess::prefs(pet);
  loaded.begin();
  EXPECT_EQ(loaded.runEndlessHi, 500);
  EXPECT_EQ(loaded.boatHi, 33);
  EXPECT_EQ(loaded.boatEndlessHi, 44);
}

static void testChessRewardByResultAndLevel() {
  const uint8_t gains[] = {1, 2, 4, 1};
  for (uint8_t level = 0; level < 4; level++) {
    Pet pet = hatchedPet(7);
    pet.trDef = 50;
    pet.joy = 30;
    pet.bond = 1;
    pet.energy = 6;
    EXPECT_EQ(pet.applyChessResult(1, level), gains[level]);
    EXPECT_EQ(pet.trDef, 50 + gains[level]);
    EXPECT_EQ(pet.joy, 50);
    EXPECT_EQ(pet.energy, 5);
    EXPECT_TRUE(pet.bond > 1);
    EXPECT_EQ(pet.applyChessResult(0, level), 0);
    EXPECT_EQ(pet.joy, 62);
    EXPECT_EQ(pet.applyChessResult(-1, level), 0);
    EXPECT_EQ(pet.joy, 70);
    EXPECT_EQ(pet.trDef, 50 + gains[level]);
  }
  Pet full = hatchedPet(7);
  full.trDef = 98;
  full.joy = 95;
  EXPECT_EQ(full.applyChessResult(1, 2), 2);
  EXPECT_EQ(full.trDef, 100);
  EXPECT_EQ(full.joy, 100);
}

static void testCleanRewardImprovesHygieneAndRecord() {
  Pet pet = hatchedPet(7);
  pet.hygiene = 40;
  pet.energy = 12;
  pet.poops = 2;
  pet.cleanHi = 5;

  uint8_t gain = pet.applyCleanResult(9);

  EXPECT_EQ(gain, 4);
  EXPECT_EQ(pet.hygiene, 87);
  EXPECT_EQ(pet.cleanHi, 9);
  EXPECT_EQ(pet.poops, 1);
  EXPECT_TRUE(pet.energy >= 8);
}

static void testTypeRewardTrainsAttackAndRecord() {
  Pet pet = hatchedPet(4);
  pet.trAtk = 99;
  pet.energy = 12;
  pet.fullness = 7;
  pet.typeHi = 3;

  uint8_t gain = pet.applyTypeResult(12);

  EXPECT_EQ(gain, 3);
  EXPECT_EQ(pet.trAtk, 100);
  EXPECT_EQ(pet.typeHi, 12);
  EXPECT_TRUE(pet.energy >= 8);
  EXPECT_TRUE(pet.fullness >= 5);
}

static void testPetEventsRewardAndClamp() {
  Pet pet = hatchedPet(4);
  pet.fullness = 95;
  pet.joy = 98;

  EXPECT_TRUE(pet.applyPetEvent(PET_EVENT_BERRY));
  EXPECT_EQ(pet.fullness, 100);
  EXPECT_EQ(pet.joy, 100);

  pet.bond = 99;
  pet.joy = 95;
  EXPECT_TRUE(pet.applyPetEvent(PET_EVENT_HEART));
  EXPECT_EQ(pet.bond, 100);
  EXPECT_EQ(pet.joy, 100);

  pet.energy = 98;
  pet.hygiene = 50;
  pet.joy = 97;
  EXPECT_TRUE(pet.applyPetEvent(PET_EVENT_SPARKLE));
  EXPECT_EQ(pet.joy, 100);
  EXPECT_EQ(pet.hygiene, 53);
}

static void testPetEventsBlockedForEggAndCeremony() {
  Pet egg;
  EXPECT_TRUE(!egg.applyPetEvent(PET_EVENT_BERRY));

  Pet pet = hatchedPet(7);
  pet.ceremony = CER_FAREWELL;
  EXPECT_TRUE(!pet.applyPetEvent(PET_EVENT_HEART));
}

static void testPersonalityIsDerivedWithoutMutating() {
  Pet pet = hatchedPet(4);
  uint8_t joy = pet.joy;
  uint8_t energy = pet.energy;
  uint8_t fullness = pet.fullness;
  uint16_t wins = pet.battleWins;

  EXPECT_EQ(pet.personality(), PERS_BALANCED);
  EXPECT_EQ(pet.joy, joy);
  EXPECT_EQ(pet.energy, energy);
  EXPECT_EQ(pet.fullness, fullness);
  EXPECT_EQ(pet.battleWins, wins);

  Pet playful = hatchedPet(7);
  playful.catchHi = 18;
  EXPECT_EQ(playful.personality(), PERS_PLAYFUL);

  Pet brave = hatchedPet(25);
  brave.battleWins = 8;
  EXPECT_EQ(brave.personality(), PERS_BRAVE);

  Pet calm = hatchedPet(1);
  calm.bond = 45;
  calm.careMistakes = 1;
  EXPECT_EQ(calm.personality(), PERS_CALM);

  Pet lazy = hatchedPet(6);
  lazy.weight = 72;
  lazy.battleWins = 20;
  EXPECT_EQ(lazy.personality(), PERS_LAZY);
}

static void testDailyGoalsProgressAndReset() {
  Pet pet = hatchedPet(4);
  pet.setClock(86400);
  pet.ensureDailyGoals();

  EXPECT_EQ(pet.dailyGoalType[0], DAILY_GOAL_CARE);
  EXPECT_EQ(pet.dailyGoalType[1], DAILY_GOAL_PLAY);
  EXPECT_EQ(pet.dailyGoalType[2], DAILY_GOAL_CATCH);
  EXPECT_TRUE(!pet.dailyGoalComplete(0));

  pet.feedCandy();
  EXPECT_EQ(pet.dailyGoalProgress[0], 1);
  EXPECT_TRUE(pet.dailyGoalComplete(0));

  pet.playResult(10);
  EXPECT_EQ(pet.dailyGoalProgress[1], 1);
  EXPECT_TRUE(pet.dailyGoalComplete(1));

  pet.applyCatchResult(3);
  EXPECT_EQ(pet.dailyGoalProgress[2], 3);
  EXPECT_TRUE(!pet.dailyGoalComplete(2));
  pet.applyCatchResult(3);
  EXPECT_EQ(pet.dailyGoalProgress[2], 5);
  EXPECT_TRUE(pet.dailyGoalComplete(2));

  pet.setClock(2 * 86400);
  pet.ensureDailyGoals();
  EXPECT_EQ(pet.dailyGoalDay, 2U);
  EXPECT_EQ(pet.dailyGoalDone, 0);
  EXPECT_EQ(pet.dailyGoalProgress[0], 0);
}

static void testDailyBattleGoalCompletesOnWinOnly() {
  Pet pet = hatchedPet(4);
  pet.setClock(3 * 86400);
  pet.ensureDailyGoals();

  EXPECT_EQ(pet.dailyGoalType[2], DAILY_GOAL_BATTLE);
  pet.applyBattleLoss();
  EXPECT_EQ(pet.dailyGoalProgress[2], 0);
  EXPECT_TRUE(!pet.dailyGoalComplete(2));

  pet.applyBattleWin(66, false);
  EXPECT_EQ(pet.dailyGoalProgress[2], 1);
  EXPECT_TRUE(pet.dailyGoalComplete(2));
}

static void testCaughtDexIsSeparateFromRaisedDex() {
  Pet pet = hatchedPet(4);

  EXPECT_EQ(pet.caughtCount(), 0);
  EXPECT_EQ(pet.knownDexCount(), 1);
  EXPECT_TRUE(!pet.isRegistered(66));

  pet.registerCaught(66);
  EXPECT_TRUE(pet.isCaught(66));
  EXPECT_TRUE(!pet.isRegistered(66));
  EXPECT_EQ(pet.caughtCount(), 1);
  EXPECT_EQ(pet.knownDexCount(), 2);

  pet.registerCaught(66);
  EXPECT_EQ(pet.caughtCount(), 1);
  EXPECT_EQ(pet.knownDexCount(), 2);
}

static void testCaughtPokemonAdvanceDailyCatchGoal() {
  Pet pet = hatchedPet(4);
  pet.setClock(86400);
  pet.ensureDailyGoals();

  EXPECT_EQ(pet.dailyGoalType[2], DAILY_GOAL_CATCH);
  EXPECT_EQ(pet.dailyGoalProgress[2], 0);

  pet.registerCaught(66);
  EXPECT_EQ(pet.dailyGoalProgress[2], 1);
  EXPECT_TRUE(!pet.dailyGoalComplete(2));

  pet.registerCaught(67);
  EXPECT_EQ(pet.dailyGoalProgress[2], 2);
  EXPECT_TRUE(!pet.dailyGoalComplete(2));
}

static void testDexRewardsApplyOnceAndCap() {
  Pet pet = hatchedPet(4);
  pet.joy = 98;

  for (int16_t dex = 10; dex <= 18; dex++) pet.registerCaught(dex);

  EXPECT_EQ(pet.knownDexCount(), 10);
  EXPECT_EQ(pet.dexRewardMask & 0x01, 0x01);
  EXPECT_EQ(pet.joy, 100);
  uint16_t mask = pet.dexRewardMask;
  uint8_t joy = pet.joy;

  EXPECT_EQ(pet.applyDexRewards(), 0);
  EXPECT_EQ(pet.dexRewardMask, mask);
  EXPECT_EQ(pet.joy, joy);

  for (int16_t dex = 19; dex <= 33; dex++) pet.registerCaught(dex);
  EXPECT_EQ(pet.knownDexCount(), 25);
  EXPECT_TRUE((pet.dexRewardMask & 0x02) != 0);
  EXPECT_TRUE(pet.bond > 0);
}

static void testCollectionRanksAndFrameSelection() {
  Pet pet = hatchedPet(4);
  EXPECT_EQ(pet.collectionRank(), 0);
  EXPECT_EQ(pet.unlockedCollectionFrameCount(), 1);
  EXPECT_TRUE(pet.setCollectionFrame(0));
  EXPECT_TRUE(!pet.setCollectionFrame(1));

  for (int16_t dex = 5; dex <= 13; dex++) pet.registerCaught(dex);
  EXPECT_EQ(pet.knownDexCount(), 10);
  EXPECT_EQ(pet.collectionRank(), 1);
  EXPECT_EQ(pet.unlockedCollectionFrameCount(), 2);
  EXPECT_TRUE(pet.setCollectionFrame(1));
  EXPECT_EQ(pet.collectionFrame, 1);
  EXPECT_TRUE(!pet.setCollectionFrame(2));

  for (int16_t dex = 14; dex <= 28; dex++) pet.registerCaught(dex);
  EXPECT_EQ(pet.knownDexCount(), 25);
  EXPECT_EQ(pet.collectionRank(), 2);
  EXPECT_TRUE(pet.setCollectionFrame(2));
  EXPECT_EQ(pet.collectionFrame, 2);

  pet.registerCaught(28);  // bereits bekannt: kein doppelter Fortschritt
  EXPECT_EQ(pet.knownDexCount(), 25);
}

static void testSpeciesChirpProfilesAreValidAndIndividual() {
  uint16_t previousSignature = 0;
  for (int16_t dex = 1; dex <= PET_COUNT; dex++) {
    SpeciesChirpProfile profile{};
    EXPECT_TRUE(speciesChirpProfile(dex, &profile));
    EXPECT_EQ(profile.count, 4);
    for (uint8_t i = 0; i < profile.count; i++) {
      EXPECT_TRUE(profile.notes[i].frequency >= 140 && profile.notes[i].frequency <= 2600);
      EXPECT_TRUE(profile.notes[i].durationMs >= 50 && profile.notes[i].durationMs <= 110);
      EXPECT_TRUE(profile.notes[i].volume >= 70 && profile.notes[i].volume <= 100);
      EXPECT_TRUE(profile.notes[i].wave <= CHIRP_SOFT);
    }
    uint16_t signature = profile.notes[2].frequency;
    EXPECT_TRUE(dex == 1 || signature != previousSignature);
    previousSignature = signature;
  }
  SpeciesChirpProfile invalid{};
  EXPECT_TRUE(!speciesChirpProfile(0, &invalid));
  EXPECT_TRUE(!speciesChirpProfile(PET_COUNT + 1, &invalid));
  EXPECT_TRUE(!speciesChirpProfile(25, nullptr));
}

static void testPetInteractionCooldownAndPersonalityBonus() {
  Pet pet = hatchedPet(1);
  pet.ageMinutes = 20;
  pet.joy = 50;
  pet.bond = 10;

  uint8_t first = pet.interactPet(true);
  EXPECT_TRUE((first & PET_INTERACT_JOY) != 0);
  EXPECT_TRUE((first & PET_INTERACT_BOND) != 0);
  EXPECT_EQ(pet.joy, 52);
  EXPECT_EQ(pet.bond, 11);

  uint8_t again = pet.interactPet(true);
  EXPECT_EQ(again, PET_INTERACT_NONE);
  EXPECT_EQ(pet.joy, 52);
  EXPECT_EQ(pet.bond, 11);

  pet.ageMinutes = 30;
  pet.catchHi = 18;  // playful: more joy
  uint8_t later = pet.interactPet(false);
  EXPECT_TRUE((later & PET_INTERACT_JOY) != 0);
  EXPECT_EQ(pet.joy, 56);
}

static void testNewPetResetsInteractionAndDecisionDeferrals() {
  Pet pet = hatchedPet(4);
  pet.ageMinutes = 500;
  EXPECT_TRUE(pet.interactPet(false) != PET_INTERACT_NONE);
  pet.ageMinutes = 15 * MINUTES_PER_LEVEL;
  pet.declineEvolve();

  pet.newEgg();
  pet.chooseStarter(4);
  pet.eggTap();
  pet.eggTap();
  pet.eggTap();
  pet.ageMinutes = 1;
  EXPECT_TRUE(pet.interactPet(false) != PET_INTERACT_NONE);
  pet.ageMinutes = 15 * MINUTES_PER_LEVEL;
  EXPECT_TRUE(pet.wantEvolveButton());

  pet.newEgg();
  pet.chooseStarter(6);
  pet.eggTap();
  pet.eggTap();
  pet.eggTap();
  pet.ageMinutes = FAREWELL_AGE_MIN;
  EXPECT_TRUE(!pet.wantFarewellButton());  // despedida desactivada: nunca se ofrece
}

static void testLevelCapsAtOneHundred() {
  Pet pet = hatchedPet(4);
  pet.ageMinutes = 99UL * MINUTES_PER_LEVEL;
  EXPECT_EQ(pet.level(), 100);
  pet.ageMinutes = 300UL * MINUTES_PER_LEVEL;
  EXPECT_EQ(pet.level(), 100);
}

static void testCeremonyCompletesToNewEgg() {
  Pet pet = hatchedPet(6);
  gMockMillis = 100;
  pet.startFarewell();
  EXPECT_EQ(pet.ceremony, CER_FAREWELL);
  gMockMillis += CEREMONY_MS + 1;
  EXPECT_TRUE(pet.update(gMockMillis));
  EXPECT_TRUE(pet.isEgg());
  EXPECT_EQ(pet.lastEnd, CER_FAREWELL);
  gMockMillis = 0;
}

static void testDeadlineHelpersHandleMillisRollover() {
  uint32_t beforeWrap = UINT32_MAX - 20U;
  uint32_t deadline = beforeWrap + 40U;
  EXPECT_TRUE(deadlineActive(beforeWrap, deadline));
  EXPECT_TRUE(!deadlineReached(beforeWrap, deadline));
  EXPECT_EQ(deadlineRemaining(beforeWrap, deadline), 40U);
  uint32_t afterWrap = 20U;
  EXPECT_TRUE(!deadlineActive(afterWrap, deadline));
  EXPECT_TRUE(deadlineReached(afterWrap, deadline));
  EXPECT_EQ(deadlineRemaining(afterWrap, deadline), 0U);
}

static void testCatchRing() {
  int common=0, rare=0;
  for (int i=1;i<=DEX_COUNT;++i) {
    CatchRing g;
    uint8_t r=rarityOf(i);
    EXPECT_EQ(g.begin(i,0,0),r!=R_EVO);
    if (r==R_LEGENDARIO) EXPECT_EQ(g.halfWidth,8);
    if (r==R_COMUN) ++common;
    if (r==R_RARO) ++rare;
  }
  EXPECT_EQ(common,283);
  EXPECT_EQ(rare,154);
  for (int dex : {66,95}) for (int bonus : {0,7}) {
    const uint32_t start=0xffffff00U;
    CatchRing g;
    EXPECT_TRUE(g.begin(dex,bonus,start));
    EXPECT_TRUE(!g.begin(66,0,start));
    EXPECT_EQ(g.halfWidth,dex==66?16:10);
    int outer=g.center+g.halfWidth, inner=g.center-g.halfWidth;
    EXPECT_EQ(g.poll(start+g.guardMs-1,true),CatchRing::Waiting);
    int previous=g.radiusAt(start), windows=0, insideMs=0;
    bool last=false;
    for (uint32_t t=0;t<4000;++t) {
      int radius=g.radiusAt(start+t);
      EXPECT_TRUE(t<=2000 ? radius>=previous : radius<=previous);
      EXPECT_EQ(radius,g.radiusAt(start+4000-t));
      previous=radius;
      bool inside=g.inside(radius);
      if (inside && !last) ++windows;
      if (inside) ++insideMs;
      last=inside;
    }
    EXPECT_EQ(windows,2);
    EXPECT_TRUE(dex==66 ? insideMs>=1498 : insideMs<1050);
    for (uint32_t t : {1000U,3000U}) {
      auto attempt=g;
      EXPECT_EQ(g.radiusAt(start+t),g.center);
      attempt.shownInside=g.inside(g.radiusAt(start+t));
      EXPECT_EQ(attempt.poll(start+t,true),CatchRing::Hit);
    }
    EXPECT_TRUE(g.inside(inner) && g.inside(outer));
    EXPECT_TRUE(!g.inside(outer+1) && !g.inside(inner-1));
    for (int radius : {outer+1,outer,g.center,inner,inner-1}) {
      auto attempt=g;
      uint32_t now=start;
      while (now-start<2000 && g.radiusAt(now)!=radius) ++now;
      EXPECT_EQ(g.radiusAt(now),radius);
      attempt.shownInside=attempt.inside(attempt.radiusAt(now));
      auto result=attempt.poll(now,true);
      EXPECT_EQ(result,(radius>outer || radius<inner)?CatchRing::Miss:CatchRing::Hit);
      EXPECT_EQ(attempt.poll(now,true),CatchRing::Waiting);
      Pet p=hatchedPet(4);
      p.joy=50; p.bond=40;
      bool hit=result==CatchRing::Hit;
      EXPECT_EQ(p.resolveWildCatch(dex,hit,false,true),hit);
      EXPECT_EQ(p.isCaught(dex),hit);
      EXPECT_EQ(p.isShinyRegistered(dex),hit);
      EXPECT_EQ(p.joy,hit?54:50);
      EXPECT_EQ(p.bond,hit?41:40);
    }
    const uint32_t end=start+4000U;
    EXPECT_EQ(g.poll(end-1,false),CatchRing::Waiting);
    auto late=g;
    EXPECT_EQ(g.poll(end,false),CatchRing::Timeout);
    EXPECT_EQ(late.poll(end,true),CatchRing::Timeout);
    EXPECT_EQ(g.poll(end+1,true),CatchRing::Waiting);
  }
  Pet p=hatchedPet(4);
  EXPECT_TRUE(p.resolveWildCatch(144,true,false,false));  // legendary
  EXPECT_TRUE(p.isCaught(144));
  EXPECT_TRUE(!p.resolveWildCatch(5,true,false,false));   // evolved form
  EXPECT_TRUE(!p.isCaught(5));
  EXPECT_TRUE(p.resolveWildCatch(EAST_FIRST,true,false,false) && p.isCaught(EAST_FIRST));
  EXPECT_TRUE(!p.resolveWildCatch(PET_COUNT,true,false,false));  // Monster Point only evolves
  EXPECT_TRUE(!wildCatchEligible(0) && !wildCatchEligible(PET_COUNT+1));
}

static void testRespectCatchHasNoCareReward() {
  Pet pet = hatchedPet(4);
  pet.bond = 40;
  pet.joy = 50;
  EXPECT_TRUE(pet.resolveWildCatch(66,true,true,false));
  EXPECT_TRUE(pet.isCaught(66));
  EXPECT_EQ(pet.joy, 50);
  EXPECT_EQ(pet.bond, 40);
}

static void testCareBonusCapsStreakContribution() {
  Pet pet;
  pet.streak = 99;
  pet.bond = 100;

  EXPECT_EQ(pet.careBonus(), 14);
}

static void testFarewellAndRunawayReadiness() {
  Pet pet = hatchedPet(6);
  pet.ageMinutes = FAREWELL_AGE_MIN;
  EXPECT_TRUE(!pet.canFarewellNow());  // forma final tras 3 dias: ya no se despide

  pet.ageMinutes = 99UL * MINUTES_PER_LEVEL;  // nivel 100
  EXPECT_EQ(pet.level(), 100);
  EXPECT_TRUE(!pet.canFarewellNow());
  EXPECT_TRUE(!pet.wantFarewellButton());

  pet.sleeping = true;
  EXPECT_TRUE(!pet.canFarewellNow());

  pet.sleeping = false;
  pet.dbgRunawayReady();
  EXPECT_TRUE(pet.feelsAbandoned());
  pet.feedSnack(1);  // any care ends it, and the creature stays
  EXPECT_TRUE(!pet.feelsAbandoned());
  EXPECT_EQ(pet.ceremony, CER_NONE);
}

static void testBattleRewardsAndProgression() {
  Pet pet = hatchedPet(25);
  pet.trDef = 99;
  pet.joy = 50;
  pet.energy = 25;
  pet.fullness = 12;
  pet.bond = 4;

  BattleReward common = pet.applyBattleWin(66, false);  // MACHOP: high ATK -> trains DEF

  EXPECT_EQ(common.stat, BATTLE_REWARD_DEF);
  EXPECT_EQ(common.amount, 1);
  EXPECT_EQ(pet.trDef, 100);
  EXPECT_EQ(pet.joy, 58);
  EXPECT_EQ(pet.energy, 25);  // the fight was paid for when it started
  EXPECT_EQ(pet.fullness, 10);
  EXPECT_TRUE(pet.bond >= 6);
  EXPECT_EQ(pet.battleWins, 1);
  EXPECT_EQ(pet.battleStreak, 1);
  EXPECT_EQ(pet.bestBattleStreak, 1);

  pet.trAtk = 98;
  BattleReward rare = pet.applyBattleWin(95, false);  // ONIX: rare, high DEF -> trains ATK

  EXPECT_EQ(rare.stat, BATTLE_REWARD_ATK);
  EXPECT_EQ(rare.amount, 2);
  EXPECT_EQ(pet.trAtk, 100);
  EXPECT_EQ(pet.battleWins, 2);
  EXPECT_EQ(pet.battleStreak, 2);
  EXPECT_EQ(pet.bestBattleStreak, 2);

  BattleReward close = pet.applyBattleWin(100, true);  // VOLTORB: high SPE -> trains SPE
  EXPECT_EQ(close.stat, BATTLE_REWARD_SPE);
  EXPECT_EQ(close.amount, 2);
  EXPECT_EQ(pet.battleStreak, 3);
  EXPECT_EQ(pet.bestBattleStreak, 3);

  pet.joy = 21;
  pet.energy = 22;
  pet.fullness = 11;
  pet.applyBattleLoss();

  EXPECT_EQ(pet.battleLosses, 1);
  EXPECT_EQ(pet.battleStreak, 0);
  EXPECT_EQ(pet.bestBattleStreak, 3);
  EXPECT_EQ(pet.joy, 20);
  EXPECT_EQ(pet.energy, 20);
  EXPECT_EQ(pet.fullness, 10);
}

static void testWildBattlesAndThrowsCostEnergy() {
  Pet pet;
  pet.begin();
  pet.chooseStarter(4);
  pet.eggTap(); pet.eggTap(); pet.eggTap();
  pet.energy = 100;
  int catches = 0;
  while (pet.spendWildBattleEnergy()) { pet.spendCatchEnergy(); ++catches; }
  EXPECT_EQ(catches, 4);
  EXPECT_EQ(pet.energy, 0);
  pet.energy = 100;
  int fights = 0;
  while (pet.spendWildBattleEnergy()) ++fights;
  EXPECT_EQ(fights, 6);

  pet.energy = 24;
  EXPECT_TRUE(!pet.restedForWildBattle() && !pet.spendWildBattleEnergy());
  EXPECT_EQ(pet.energy, 24);
  pet.energy = 25;
  EXPECT_TRUE(pet.spendWildBattleEnergy());
  EXPECT_EQ(pet.energy, 10);
  Pet loaded;
  PetTestAccess::prefs(loaded) = PetTestAccess::prefs(pet);
  loaded.begin();
  EXPECT_EQ(loaded.energy, 10);  // switching off does not refund a fight
  pet.energy = 4;                // a throw after a win is never refused
  pet.spendCatchEnergy();
  EXPECT_EQ(pet.energy, 0);

  pet.energy = 100;
  pet.sleeping = true;
  EXPECT_TRUE(!pet.spendWildBattleEnergy());
  pet.energy = 0;
  int minutes = 0;
  pet.update(PET_TICK_MS);
  pet.energy = 0;
  while (pet.energy < 100) { ++minutes; pet.update((minutes + 1) * PET_TICK_MS); }
  EXPECT_EQ(minutes, 17);
  Pet egg;
  egg.energy = 100;
  EXPECT_TRUE(!egg.spendWildBattleEnergy());
  EXPECT_EQ(egg.energy, 100);
}

static void testExpeditionStartAndClaim() {
  Pet pet = hatchedPet(4);
  pet.energy = 100;

  EXPECT_TRUE(pet.canStartExpedition(15, 1000));
  EXPECT_TRUE(pet.startExpedition(15, 1000, 99, 2));
  EXPECT_EQ(pet.energy, 88);
  EXPECT_EQ(pet.expeditionEndEpoch, 1900u);
  EXPECT_EQ(pet.expeditionRewardItem, EXP_ITEM_CARE);
  EXPECT_TRUE(pet.expeditionActive(1899));
  EXPECT_TRUE(!pet.expeditionReady(1899));
  EXPECT_TRUE(!pet.startExpedition(30, 1100, 0));
  EXPECT_EQ(pet.claimExpedition(1899), EXP_ITEM_NONE);

  EXPECT_EQ(pet.claimExpedition(1900), EXP_ITEM_CARE);
  EXPECT_EQ(pet.itemCounts[EXP_ITEM_CARE], 1);
  EXPECT_EQ(pet.expeditionEndEpoch, 0u);
  EXPECT_EQ(pet.expeditionRewardItem, EXP_ITEM_NONE);
}

static void testTrainRewardAfterFullTraining() {
  Pet pet = hatchedPet(252);
  pet.energy = 100;
  EXPECT_TRUE(pet.startExpedition(15, 1000, 0, 3, EXP_SITE_VOLCANO));
  EXPECT_EQ(pet.expeditionRewardItem, EXP_ITEM_TRAIN);
  pet.trAtk = pet.trDef = pet.trSpe = 100;
  for (uint8_t i = 0; i < EXP_ITEM_COUNT; i++) pet.itemCounts[i] = EXP_ITEM_MAX;
  EXPECT_EQ(pet.claimExpedition(1900), EXP_ITEM_NONE);  // full bag: use an item first
  EXPECT_TRUE(pet.useExpeditionItem(EXP_ITEM_CARE));
  EXPECT_EQ(pet.expeditionReward(), EXP_ITEM_CARE);  // the card shows what claiming gives
  EXPECT_EQ(pet.claimExpedition(1900), EXP_ITEM_CARE);
  EXPECT_EQ(pet.itemCounts[EXP_ITEM_CARE], EXP_ITEM_MAX);
  EXPECT_EQ(pet.swapBlock(), SWAP_OK);
}

static void testHoennExpeditionSitesSealsAndMedal() {
  Pet pet = hatchedPet(252);
  pet.energy = 100;
  EXPECT_TRUE(!pet.startExpedition(15, 1000, 99, 0, EXP_SITE_NONE));
  EXPECT_TRUE(pet.startExpedition(15, 1000, 99, 0, EXP_SITE_COAST));
  EXPECT_EQ(pet.expeditionRewardItem, EXP_ITEM_ENERGY);
  EXPECT_EQ(pet.claimExpedition(1900), EXP_ITEM_ENERGY);
  EXPECT_TRUE(pet.hasHoennSeal(EXP_SITE_COAST));
  EXPECT_EQ(pet.hoennSealCount(), 1);

  pet.energy = 100;
  EXPECT_TRUE(pet.startExpedition(15, 2000, 0, 3, EXP_SITE_VOLCANO));
  EXPECT_EQ(pet.expeditionRewardItem, EXP_ITEM_TRAIN);
  EXPECT_EQ(pet.claimExpedition(2900), EXP_ITEM_TRAIN);
  EXPECT_TRUE(pet.hasHoennSeal(EXP_SITE_VOLCANO));

  pet.energy = 100;
  EXPECT_TRUE(pet.startExpedition(15, 3000, 99, 0, EXP_SITE_FOREST));
  EXPECT_EQ(pet.expeditionRewardItem, EXP_ITEM_CARE);
  EXPECT_EQ(pet.claimExpedition(3900), EXP_ITEM_CARE);
  EXPECT_EQ(pet.hoennSealCount(), 3);
  EXPECT_TRUE(pet.hasMedal(MED_HOENN_EXPLORER));
  uint8_t backup[Pet::BACKUP_MAX_BYTES] = {};
  size_t backupSize = pet.exportBackup(backup, sizeof(backup));
  Pet restored;
  EXPECT_TRUE(restored.importBackup(backup, backupSize));
  EXPECT_EQ(restored.hoennSealCount(), 3);
  EXPECT_TRUE(restored.hasMedal(MED_HOENN_EXPLORER));
}

static void testExpeditionRequirementsAndTrainingChances() {
  Pet egg;
  EXPECT_TRUE(!egg.canStartExpedition(15, 1000));
  EXPECT_EQ(egg.itemCounts[0], 0);

  Pet pet = hatchedPet(1);
  pet.energy = 100;
  EXPECT_EQ(Pet::expeditionEnergyCost(15), 12);
  EXPECT_EQ(Pet::expeditionEnergyCost(30), 20);
  EXPECT_EQ(Pet::expeditionEnergyCost(60), 32);
  EXPECT_EQ(Pet::expeditionEnergyCost(20), 255);
  EXPECT_EQ(pet.expeditionTrainingChance(15), 8);
  EXPECT_EQ(pet.expeditionTrainingChance(30), 15);
  EXPECT_EQ(pet.expeditionTrainingChance(60), 25);

  pet.fullness = pet.joy = pet.energy = pet.hygiene = 60;
  pet.bond = 20;
  EXPECT_EQ(pet.expeditionTrainingChance(15), 13);
  EXPECT_EQ(pet.expeditionTrainingChance(30), 22);
  EXPECT_EQ(pet.expeditionTrainingChance(60), 35);

  pet.fullness = pet.joy = pet.energy = pet.hygiene = 80;
  pet.bond = 50;
  EXPECT_EQ(pet.expeditionTrainingChance(15), 18);
  EXPECT_EQ(pet.expeditionTrainingChance(30), 30);
  EXPECT_EQ(pet.expeditionTrainingChance(60), 45);

  pet.sleeping = true;
  EXPECT_TRUE(!pet.canStartExpedition(15, 1000));
  pet.sleeping = false;
  pet.energy = 11;
  EXPECT_TRUE(!pet.canStartExpedition(15, 1000));
  pet.energy = 100;
  pet.ceremony = CER_FAREWELL;
  EXPECT_TRUE(!pet.canStartExpedition(15, 1000));
  pet.ceremony = CER_NONE;
  for (uint8_t i = 0; i < EXP_ITEM_COUNT; i++) pet.itemCounts[i] = EXP_ITEM_MAX;
  EXPECT_TRUE(pet.expeditionInventoryFull());
  EXPECT_TRUE(!pet.canStartExpedition(15, 1000));
}

static void testExpeditionItemsCapAndConsumeSafely() {
  Pet pet = hatchedPet(7);
  pet.itemCounts[EXP_ITEM_SNACK] = 1;
  pet.fullness = 90;
  pet.joy = 98;
  EXPECT_TRUE(pet.useExpeditionItem(EXP_ITEM_SNACK));
  EXPECT_EQ(pet.fullness, 100);
  EXPECT_EQ(pet.joy, 100);
  EXPECT_EQ(pet.itemCounts[EXP_ITEM_SNACK], 0);

  pet.itemCounts[EXP_ITEM_ENERGY] = 1;
  pet.energy = 80;
  EXPECT_TRUE(pet.useExpeditionItem(EXP_ITEM_ENERGY));
  EXPECT_EQ(pet.energy, 100);

  pet.itemCounts[EXP_ITEM_CARE] = 1;
  pet.hygiene = 80;
  pet.poops = 1;
  EXPECT_TRUE(pet.useExpeditionItem(EXP_ITEM_CARE));
  EXPECT_EQ(pet.hygiene, 100);
  EXPECT_EQ(pet.poops, 0);

  pet.itemCounts[EXP_ITEM_TRAIN] = 1;
  pet.trAtk = 99;
  EXPECT_TRUE(!pet.useExpeditionItem(EXP_ITEM_TRAIN));
  EXPECT_EQ(pet.itemCounts[EXP_ITEM_TRAIN], 1);
  EXPECT_TRUE(pet.useExpeditionItem(EXP_ITEM_TRAIN, TRAIN_STAT_ATK));
  EXPECT_EQ(pet.trAtk, 100);
  EXPECT_EQ(pet.itemCounts[EXP_ITEM_TRAIN], 0);

  pet.itemCounts[EXP_ITEM_TRAIN] = 1;
  pet.trAtk = pet.trDef = pet.trSpe = 100;
  EXPECT_TRUE(!pet.useExpeditionItem(EXP_ITEM_TRAIN, TRAIN_STAT_DEF));
  EXPECT_EQ(pet.itemCounts[EXP_ITEM_TRAIN], 1);
}

static void testExpeditionHudStates() {
  Pet egg;
  EXPECT_EQ(egg.expeditionHudState(1000), EXP_HUD_HIDDEN);

  Pet pet = hatchedPet(4);
  EXPECT_EQ(pet.expeditionHudState(1000), EXP_HUD_HIDDEN);

  pet.itemCounts[EXP_ITEM_SNACK] = 2;
  pet.itemCounts[EXP_ITEM_TRAIN] = 1;
  EXPECT_EQ(pet.expeditionItemCount(), 3);
  EXPECT_EQ(pet.expeditionHudState(1000), EXP_HUD_BAG);

  pet.expeditionEndEpoch = 1100;
  pet.expeditionRewardItem = EXP_ITEM_CARE;
  EXPECT_EQ(pet.expeditionHudState(1099), EXP_HUD_ACTIVE);
  EXPECT_EQ(pet.expeditionHudState(1100), EXP_HUD_READY);

  pet.ceremony = CER_FAREWELL;
  EXPECT_EQ(pet.expeditionHudState(1100), EXP_HUD_HIDDEN);
}

static const uint32_t kNoonEpoch = 1767276000UL;   // 2026-01-01 14:00 UTC
static const uint32_t kNightEpoch = 1767225600UL;  // 2026-01-01 00:00 UTC
static const uint32_t kMorningEpoch = 1767254400UL; // 2026-01-01 08:00 UTC

static void testDayphaseHelpers() {
  EXPECT_EQ(sceneHourFromEpoch(0), 13);
  EXPECT_EQ(sceneHourFromEpoch(kNoonEpoch), 14);
  EXPECT_EQ(sceneHourFromEpoch(kNightEpoch), 0);
  EXPECT_EQ(sceneHourFromEpoch(kMorningEpoch), 8);
  EXPECT_EQ(dayPhaseFromEpoch(kMorningEpoch), 0);
  EXPECT_EQ(dayPhaseFromEpoch(kNoonEpoch), 1);
  EXPECT_EQ(dayPhaseFromEpoch(kNightEpoch), 3);
  EXPECT_EQ(nightFoodDrop(kNoonEpoch), 2);
  EXPECT_EQ(nightFoodDrop(kNightEpoch), 1);
  EXPECT_TRUE(isVisualNight(20, false));
  EXPECT_TRUE(!isVisualNight(14, false));
  EXPECT_TRUE(isVisualNight(14, true));
}

static void testNightHungerDropsSlowerWhenAwake() {
  Pet dayPet = hatchedPet(4);
  dayPet.fullness = 80;
  dayPet.sleeping = false;
  dayPet.lastSeenEpoch = kNoonEpoch;
  gMockMillis = 0;
  EXPECT_TRUE(dayPet.update(PET_TICK_MS));
  EXPECT_EQ(dayPet.fullness, 78);

  Pet nightPet = hatchedPet(4);
  nightPet.fullness = 80;
  nightPet.sleeping = false;
  nightPet.lastSeenEpoch = kNightEpoch;
  gMockMillis = 0;
  EXPECT_TRUE(nightPet.update(PET_TICK_MS));
  EXPECT_EQ(nightPet.fullness, 79);
  gMockMillis = 0;
}

static void testOfflineNightHungerUsesHourOfEachMinute() {
  Pet pet = hatchedPet(4);
  pet.setClock(kNightEpoch);
  pet.fullness = 80;
  pet.sleeping = false;
  pet.syncClock(kNightEpoch + 5UL * 60UL);
  EXPECT_EQ(pet.fullness, 75);

  Pet dayPet = hatchedPet(4);
  dayPet.setClock(kNoonEpoch);
  dayPet.fullness = 80;
  dayPet.sleeping = false;
  dayPet.syncClock(kNoonEpoch + 5UL * 60UL);
  EXPECT_EQ(dayPet.fullness, 70);
}

static void testShakePlayHasCooldownAndDailyCap() {
  Pet pet = hatchedPet(4);
  pet.joy = 50;
  pet.lastSeenEpoch = kNoonEpoch;
  gMockMillis = 1000;
  EXPECT_TRUE(pet.applyShake());
  EXPECT_EQ(pet.joy, 53);
  EXPECT_TRUE(!pet.applyShake());
  gMockMillis += 25000;
  EXPECT_TRUE(pet.applyShake());
  EXPECT_EQ(pet.joy, 56);

  pet.sleeping = true;
  gMockMillis += 25000;
  EXPECT_TRUE(!pet.applyShake());
  pet.sleeping = false;

  for (int i = 0; i < 6; i++) {
    gMockMillis += 25000;
    EXPECT_TRUE(pet.applyShake());
  }
  gMockMillis += 25000;
  EXPECT_TRUE(!pet.applyShake());
  gMockMillis = 0;
}

static void testWalkingDoesNotSaveEveryStep() {
  Pet pet = hatchedPet(252);
  pet.energy = 100;
  PetTestAccess::prefs(pet).putBool("init", true);
  PetTestAccess::save(pet);
  auto walk = [&pet](int steps, uint32_t now) {
    int saves = 0;
    while (steps--) {
      pet.applyWalk(1, now);
      if (pet.savePending()) saves++;
      pet.flushSave();
    }
    return saves;
  };
  EXPECT_TRUE(walk(1000, 1000) < 40);  // every 100 steps, joy, bond and the daily goal
  EXPECT_TRUE(pet.startExpedition(60, 1000, 99, 3, EXP_SITE_COAST, 99));
  const int goal = Pet::expeditionStepGoal(60);
  EXPECT_TRUE(walk(goal, 1100) < goal / 10);
  EXPECT_TRUE(pet.expeditionWalkBonusEarned());
  Pet loaded;
  PetTestAccess::prefs(loaded) = PetTestAccess::prefs(pet);
  loaded.begin();
  EXPECT_TRUE(loaded.expeditionWalkBonusEarned());  // reaching the goal asks for a save
  EXPECT_TRUE(walk(1000, 1200) < 40);
}

static void testWalkGivesCappedJoyAndBond() {
  Pet pet = hatchedPet(4);
  pet.joy = 40;
  pet.bond = 10;
  pet.lastSeenEpoch = kNoonEpoch;
  EXPECT_EQ(pet.applyWalk(40), 1);
  EXPECT_EQ(pet.joy, 41);
  EXPECT_EQ(pet.applyWalk(40 * 10), 5);
  EXPECT_EQ(pet.joy, 46);

  Pet bonded = hatchedPet(4);
  bonded.bond = 10;
  bonded.lastSeenEpoch = kNoonEpoch;
  bonded.applyWalk(150);
  EXPECT_EQ(bonded.bond, 11);
  bonded.applyWalk(150);
  EXPECT_EQ(bonded.bond, 12);
  bonded.applyWalk(150);
  EXPECT_EQ(bonded.bond, 12);

  Pet egg;
  egg.speciesId = -1;
  EXPECT_EQ(egg.applyWalk(80), 0);
}

static void testStepCounterRewardsAndDailyReset() {
  Pet pet = hatchedPet(4);
  pet.lastSeenEpoch = kNoonEpoch;
  pet.joy = 40;

  pet.applyWalk(500);
  EXPECT_EQ(pet.stepsToday, 500U);
  EXPECT_EQ(pet.stepsTotal, 500U);
  EXPECT_TRUE(pet.stepGoalComplete(0));
  EXPECT_EQ(pet.itemCounts[EXP_ITEM_SNACK], 1);

  pet.applyWalk(1500);
  EXPECT_EQ(pet.stepsToday, 2000U);
  EXPECT_TRUE(pet.stepGoalComplete(1));
  EXPECT_EQ(pet.itemCounts[EXP_ITEM_ENERGY], 1);

  pet.applyWalk(3000);
  EXPECT_EQ(pet.stepsToday, 5000U);
  EXPECT_TRUE(pet.stepGoalComplete(2));
  EXPECT_EQ(pet.itemCounts[EXP_ITEM_TRAIN], 1);
  EXPECT_EQ(pet.stepCatchBonus(), 5);
  EXPECT_EQ(pet.stepShinyChancePer4096(), 31);

  Pet longWalk = hatchedPet(7);
  longWalk.lastSeenEpoch = kNoonEpoch;
  longWalk.applyWalk(10000);
  EXPECT_EQ(longWalk.stepTrailRank(), 1);
  EXPECT_EQ(longWalk.stepShinyChancePer4096(), 33);
  longWalk.applyWalk(40000);
  EXPECT_EQ(longWalk.stepTrailRank(), 2);
  EXPECT_EQ(longWalk.stepCatchBonus(), 5);

  // Ein neuer RTC-Tag loescht nur den Tageswert, nicht den Gesamtwert.
  pet.setClock(kNoonEpoch + 86400UL);
  EXPECT_EQ(pet.stepsToday, 0U);
  EXPECT_EQ(pet.stepsTotal, 5000U);
  EXPECT_TRUE(!pet.stepGoalComplete(0));
}

static void testStepCounterWorksForEggAndShinyCatchRegistration() {
  Pet egg;
  egg.lastSeenEpoch = kNoonEpoch;
  EXPECT_EQ(egg.applyWalk(80), 0);
  EXPECT_EQ(egg.stepsToday, 80U);
  EXPECT_EQ(egg.stepsTotal, 80U);

  Pet pet = hatchedPet(4);
  EXPECT_TRUE(pet.resolveWildCatch(66,true,false,true));
  EXPECT_TRUE(pet.isCaught(66));
  EXPECT_TRUE(pet.isShinyRegistered(66));
}

static void testMorningGreetingOncePerDay() {
  Pet pet = hatchedPet(4);
  pet.joy = 40;
  pet.lastSeenEpoch = kMorningEpoch;
  EXPECT_TRUE(pet.takeMorningGreeting());
  EXPECT_EQ(pet.joy, 42);
  EXPECT_TRUE(!pet.takeMorningGreeting());

  pet.lastSeenEpoch = kNoonEpoch;
  EXPECT_TRUE(!pet.takeMorningGreeting());
}

static bool hasEvolutionTarget(const Pet &pet, int16_t target) {
  for (uint8_t i = 0; i < pet.evolutionOptionCount(); i++)
    if (pet.evolutionOption(i) == target) return true;
  return false;
}

static void testGen2EvolutionBranches() {
  Pet eevee = hatchedPet(133);
  eevee.ageMinutes = 30 * MINUTES_PER_LEVEL;
  eevee.bond = 50;
  eevee.lastSeenEpoch = 1767276000UL;  // daytime
  EXPECT_EQ(eevee.evolutionOptionCount(), 4);
  EXPECT_TRUE(hasEvolutionTarget(eevee, 134));
  EXPECT_TRUE(hasEvolutionTarget(eevee, 135));
  EXPECT_TRUE(hasEvolutionTarget(eevee, 136));
  EXPECT_TRUE(hasEvolutionTarget(eevee, 196));
  EXPECT_TRUE(!hasEvolutionTarget(eevee, 197));

  eevee.lastSeenEpoch = 1767225600UL;  // night
  EXPECT_EQ(eevee.evolutionOptionCount(), 4);
  EXPECT_TRUE(hasEvolutionTarget(eevee, 197));
  EXPECT_TRUE(!hasEvolutionTarget(eevee, 196));

  Pet tyrogue = hatchedPet(236);
  tyrogue.ageMinutes = 20 * MINUTES_PER_LEVEL;
  tyrogue.geneAtk = tyrogue.geneDef = 100;
  tyrogue.trAtk = 80;
  EXPECT_EQ(tyrogue.evolutionOptionCount(), 1);
  EXPECT_EQ(tyrogue.evolutionOption(0), 106);
  tyrogue.trDef = 80;
  EXPECT_EQ(tyrogue.evolutionOptionCount(), 1);
  EXPECT_EQ(tyrogue.evolutionOption(0), 237);
}

static void testGen2StarterFamiliesAndDexCompletion() {
  EXPECT_EQ(DEX_TBL[152].evolvesTo, 153);
  EXPECT_EQ(DEX_TBL[153].evolvesTo, 154);
  EXPECT_EQ(DEX_TBL[155].evolvesTo, 156);
  EXPECT_EQ(DEX_TBL[156].evolvesTo, 157);
  EXPECT_EQ(DEX_TBL[158].evolvesTo, 159);
  EXPECT_EQ(DEX_TBL[159].evolvesTo, 160);
  EXPECT_EQ(DEX_TBL[152].bHp, 45);
  EXPECT_EQ(DEX_TBL[157].bSpe, 100);
  EXPECT_EQ(DEX_TBL[160].bAtk, 105);

  Pet pet = hatchedPet(152);
  EXPECT_EQ(pet.speciesId, 152);
  EXPECT_TRUE(pet.isRegistered(152));
  EXPECT_TRUE(!pet.isRegistered(160));

  for (int16_t dex = 1; dex <= PET_COUNT; dex++) pet.registerCaught(dex);
  EXPECT_EQ(pet.knownDexCount(), PET_COUNT);
  EXPECT_EQ(pet.collectionRank(), 10);
  EXPECT_EQ(pet.nextDexGoal(), 386);  // last collection goal stays at the Gen 3 dex; Gen 6 entries are extras
  EXPECT_EQ(pet.unlockedCollectionFrameCount(), 11);
  EXPECT_TRUE(pet.setCollectionFrame(10));
}

static void testGen3DataAndEvolutionBranches() {
  EXPECT_EQ(DEX_TBL[252].evolvesTo, 253);
  EXPECT_EQ(DEX_TBL[255].evolvesTo, 256);
  EXPECT_EQ(DEX_TBL[258].evolvesTo, 259);
  EXPECT_EQ(DEX_TBL[299].evolvesTo, 0);  // Nosepass -> Probopass is Gen 4
  EXPECT_EQ(DEX_TBL[386].bAtk, 150);
  EXPECT_EQ(DEX_TBL[386].type1, TYPE_PSYCHIC);
  // Gen 6 Froakie line (local ids 387-389, sprites from PMD 656-658)
  EXPECT_EQ(DEX_COUNT, 984);
  EXPECT_EQ(DEX_TBL[387].evolvesTo, 388);
  EXPECT_EQ(DEX_TBL[387].evolveLevel, 16);
  EXPECT_EQ(DEX_TBL[388].evolvesTo, 389);
  EXPECT_EQ(DEX_TBL[388].evolveLevel, 36);
  EXPECT_EQ(DEX_TBL[389].evolvesTo, 0);
  EXPECT_EQ(DEX_TBL[389].bSpe, 122);
  EXPECT_EQ(DEX_TBL[389].type1, TYPE_WATER);
  EXPECT_EQ(DEX_TBL[389].type2, TYPE_DARK);
  // Kalos starters: Chespin 390-392, Fennekin 393-395
  EXPECT_EQ(DEX_TBL[390].evolvesTo, 391);
  EXPECT_EQ(DEX_TBL[391].evolvesTo, 392);
  EXPECT_EQ(DEX_TBL[392].evolvesTo, 0);
  EXPECT_EQ(DEX_TBL[392].bDef, 122);
  EXPECT_EQ(DEX_TBL[392].type2, TYPE_FIGHTING);
  EXPECT_EQ(DEX_TBL[393].evolvesTo, 394);
  EXPECT_EQ(DEX_TBL[394].evolvesTo, 395);
  EXPECT_EQ(DEX_TBL[395].evolvesTo, 0);
  EXPECT_EQ(DEX_TBL[395].bSpe, 104);
  EXPECT_EQ(DEX_TBL[395].type2, TYPE_PSYCHIC);

  Pet wurmple = hatchedPet(265);
  wurmple.ageMinutes = 7 * MINUTES_PER_LEVEL;
  EXPECT_TRUE(hasEvolutionTarget(wurmple, 266));
  EXPECT_TRUE(hasEvolutionTarget(wurmple, 268));

  Pet nincada = hatchedPet(290);
  nincada.ageMinutes = 20 * MINUTES_PER_LEVEL;
  EXPECT_TRUE(hasEvolutionTarget(nincada, 291));
  EXPECT_TRUE(hasEvolutionTarget(nincada, 292));

  Pet azurill = hatchedPet(298);
  azurill.ageMinutes = 10 * MINUTES_PER_LEVEL;
  azurill.bond = 50;
  EXPECT_EQ(azurill.evolutionOptionCount(), 1);
  EXPECT_EQ(azurill.evolutionOption(0), 183);

  Pet feebas = hatchedPet(349);
  feebas.ageMinutes = 30 * MINUTES_PER_LEVEL;
  feebas.bond = 50;
  EXPECT_EQ(feebas.evolutionOptionCount(), 1);
  EXPECT_EQ(feebas.evolutionOption(0), 350);

  Pet clamperl = hatchedPet(366);
  clamperl.ageMinutes = 40 * MINUTES_PER_LEVEL;
  EXPECT_TRUE(hasEvolutionTarget(clamperl, 367));
  EXPECT_TRUE(hasEvolutionTarget(clamperl, 368));

  const int16_t highLevelEvolutions[][2] = {
    {305, 306}, {329, 330}, {364, 365}, {372, 373}, {375, 376}
  };
  const uint8_t expectedLevels[] = {42, 45, 44, 50, 45};
  for (size_t i = 0; i < sizeof(highLevelEvolutions) / sizeof(highLevelEvolutions[0]); i++) {
    Pet candidate = hatchedPet(highLevelEvolutions[i][0]);
    uint8_t required = candidate.evolutionRequiredLevelFor(highLevelEvolutions[i][1]);
    EXPECT_EQ(required, expectedLevels[i]);
    candidate.ageMinutes = (uint32_t)(required - 1) * MINUTES_PER_LEVEL;
    EXPECT_TRUE(hasEvolutionTarget(candidate, highLevelEvolutions[i][1]));
  }

  EXPECT_EQ(wurmple.evolutionRequiredLevelFor(266), 7);
  EXPECT_EQ(wurmple.evolutionRequiredLevelFor(268), 7);
  EXPECT_EQ(clamperl.evolutionRequiredLevelFor(367), 40);
  EXPECT_EQ(clamperl.evolutionRequiredLevelFor(368), 40);
}

static std::vector<uint8_t> validThumbBlob() {
  return {
    'T', 'P', 'T', 'H', 2, 0,
    14, 0, 0, 0, 20, 0, 0, 0,
    1, 1, 1, 0x34, 0x12, 0,
    1, 1, 1, 0x78, 0x56, 0xFF
  };
}

static void testThumbBlobValidation() {
  std::vector<uint8_t> blob = validThumbBlob();
  uint16_t count = 0;
  EXPECT_TRUE(validateThumbBlob(blob.data(), blob.size(), DEX_COUNT, &count));
  EXPECT_EQ(count, 2);

  std::vector<uint8_t> truncated = blob;
  truncated.pop_back();
  EXPECT_TRUE(!validateThumbBlob(truncated.data(), truncated.size(), DEX_COUNT));

  std::vector<uint8_t> badOffset = blob;
  badOffset[6] = 2;
  EXPECT_TRUE(!validateThumbBlob(badOffset.data(), badOffset.size(), DEX_COUNT));

  std::vector<uint8_t> badPixel = blob;
  badPixel.back() = 1;
  EXPECT_TRUE(!validateThumbBlob(badPixel.data(), badPixel.size(), DEX_COUNT));

  EXPECT_TRUE(!validateThumbBlob(blob.data(), blob.size(), 1));
}

static void testSaveBackupRoundTripAndValidation() {
  Pet original;
  original.speciesId = 252;
  original.shiny = true;
  original.fullness = 47;
  original.stepsTotal = 123456;
  original.stepsToday = 321;
  original.registerCaught(384, true);
  original.rename("SEBACKUP");
  uint8_t blob[Pet::BACKUP_MAX_BYTES] = {};
  size_t size = original.exportBackup(blob, sizeof(blob));
  EXPECT_TRUE(size > 16 && size <= sizeof(blob));
  Pet restored;
  EXPECT_TRUE(restored.importBackup(blob, size));
  EXPECT_EQ(restored.speciesId, 252);
  EXPECT_TRUE(restored.shiny);
  EXPECT_EQ(restored.fullness, 47);
  EXPECT_EQ(restored.stepsTotal, 123456U);
  EXPECT_TRUE(restored.isCaught(384));
  EXPECT_TRUE(restored.isShinyRegistered(384));
  EXPECT_TRUE(!restored.importBackup(blob, size - 1));
  blob[size - 1] ^= 0x01;
  EXPECT_TRUE(!restored.importBackup(blob, size));
}

// Backups written while the dex held #1-389 carry 49-byte bitmaps (v2 full size, v1 shorter).
// They must still restore after the bitmaps grew to 50 bytes.
static void refreshBackupHeader(std::vector<uint8_t> &blob, uint16_t version) {
  blob[4] = (uint8_t)(version & 255); blob[5] = (uint8_t)(version >> 8);
  blob[6] = (uint8_t)(blob.size() & 255); blob[7] = (uint8_t)(blob.size() >> 8);
  memset(blob.data() + 8, 0, 4);
  uint32_t hash = 2166136261UL;
  for (uint8_t b : blob) hash = (hash ^ b) * 16777619UL;
  memcpy(blob.data() + 8, &hash, 4);
}

static void testBackupsWithOldDexBitmaps() {
  Pet src = hatchedPet(252);
  src.registerCaught(384, true);
  src.registerCaught(389, true);  // last byte of the old 49-byte bitmap (dex 385-392)
  src.registerCaught(10, false);
  src.rename("OLD49");
  uint8_t cur[Pet::BACKUP_MAX_BYTES] = {};
  const size_t n = src.exportBackup(cur, sizeof(cur));
  const size_t tail = 12 + 1 + 2 + 1;  // nick + expedition minutes/steps/bonus follow dexCaught
  const size_t first = n - tail - 3 * DEX_BITMAP_BYTES;
  auto narrow = [&](size_t bytes) {
    std::vector<uint8_t> blob(cur,cur+first);
    for(int k=0;k<3;k++) {
      const auto *start=cur+first+k*DEX_BITMAP_BYTES;
      blob.insert(blob.end(),start,start+bytes);
    }
    blob.insert(blob.end(),cur+n-tail,cur+n);
    return blob;
  };
  auto v3=narrow(50);
  refreshBackupHeader(v3,3);
  Pet fromV3;
  EXPECT_TRUE(fromV3.importBackup(v3.data(),v3.size()));
  EXPECT_TRUE(fromV3.isCaught(389) && fromV3.isShinyRegistered(384));
  EXPECT_TRUE(!fromV3.isCaught(984));
  v3.back()^=1;
  EXPECT_TRUE(!fromV3.importBackup(v3.data(),v3.size()));
  auto v2=narrow(49);
  EXPECT_EQ(v2.size(),size_t(310));
  refreshBackupHeader(v2, 2);
  Pet restored;
  EXPECT_TRUE(restored.importBackup(v2.data(), v2.size()));
  EXPECT_EQ(restored.speciesId, 252);
  EXPECT_TRUE(restored.isCaught(384));
  EXPECT_TRUE(restored.isShinyRegistered(384));
  EXPECT_TRUE(restored.isCaught(10));
  EXPECT_TRUE(restored.isCaught(389));
  EXPECT_TRUE(restored.isShinyRegistered(389));
  EXPECT_TRUE(!restored.isCaught(395));
  EXPECT_TRUE(restored.nick[0] == 'O' && restored.nick[4] == '9');

  std::vector<uint8_t> tampered = v2; tampered.back() ^= 1;
  EXPECT_TRUE(!restored.importBackup(tampered.data(), tampered.size()));
  std::vector<uint8_t> wrongVersion = v2; refreshBackupHeader(wrongVersion, 1);
  EXPECT_TRUE(!restored.importBackup(wrongVersion.data(), wrongVersion.size()));

  // v1: no expedition tail (4 bytes) ...
  std::vector<uint8_t> v1(v2.begin(), v2.end() - 4);
  refreshBackupHeader(v1, 1);
  Pet fromV1;
  EXPECT_TRUE(fromV1.importBackup(v1.data(), v1.size()));
  EXPECT_EQ(fromV1.speciesId, 252);
  EXPECT_TRUE(fromV1.isCaught(384));
  EXPECT_TRUE(fromV1.isCaught(389));
  EXPECT_TRUE(fromV1.isRegistered(252));
  EXPECT_TRUE(fromV1.nick[0] == 'O' && fromV1.nick[4] == '9');
  // ... and without expeditionSite (2 bytes before the dex bitmaps)
  std::vector<uint8_t> v1b = v1; v1b.erase(v1b.begin() + 35, v1b.begin() + 37);
  refreshBackupHeader(v1b, 1);
  Pet fromV1b;
  EXPECT_TRUE(fromV1b.importBackup(v1b.data(), v1b.size()));
  EXPECT_EQ(fromV1b.speciesId, 252);
  EXPECT_TRUE(fromV1b.isShinyRegistered(384));
  EXPECT_TRUE(fromV1b.isCaught(389));
  EXPECT_TRUE(fromV1b.isRegistered(252));
  EXPECT_TRUE(fromV1b.nick[0] == 'O' && fromV1b.nick[4] == '9');

  // A current v3 export round-trips, and a v2 label on a current-size blob is rejected.
  Pet again;
  EXPECT_TRUE(again.importBackup(cur, n));
  std::vector<uint8_t> v2Label(cur, cur + n); refreshBackupHeader(v2Label, 2);
  EXPECT_TRUE(!again.importBackup(v2Label.data(), v2Label.size()));
}

static void testExpeditionWalkingBonus() {
  const uint8_t durations[] = {15, 30, 60};
  const uint16_t goals[] = {250, 500, 1000};
  for (uint8_t d=0; d<3; ++d) for (uint8_t site=0; site<3; ++site) {
    Pet p=hatchedPet(252); p.energy=100;
    p.applyWalk(30, 999);
    EXPECT_TRUE(p.startExpedition(durations[d], 1000, 99, 3, (ExpeditionSite)site, 99));
    EXPECT_EQ(p.expeditionSteps, 0);
    p.applyWalk(5, 999); EXPECT_EQ(p.expeditionSteps, 0);
    p.applyWalk(goals[d]-1, 1001); EXPECT_TRUE(!p.expeditionWalkBonusEarned());
    p.applyWalk(1, p.expeditionEndEpoch-1); EXPECT_TRUE(p.expeditionWalkBonusEarned());
    p.applyWalk(30, p.expeditionEndEpoch); EXPECT_EQ(p.expeditionSteps, goals[d]);
    uint8_t bytes[Pet::BACKUP_MAX_BYTES]; size_t n=p.exportBackup(bytes,sizeof(bytes));
    Pet restored; EXPECT_TRUE(restored.importBackup(bytes,n));
    EXPECT_EQ(restored.expeditionSteps, goals[d]); EXPECT_EQ(restored.expeditionBonusItem,p.expeditionBonusItem);
    restored.expeditionSteps=0; restored.begin();
    EXPECT_EQ(restored.expeditionSteps, goals[d]);
    auto bonus=(ExpeditionItem)p.expeditionBonusItem;
    uint8_t before=p.itemCounts[bonus];
    EXPECT_TRUE(p.claimExpedition(p.expeditionEndEpoch)!=EXP_ITEM_NONE);
    EXPECT_TRUE(p.itemCounts[bonus]>before); EXPECT_EQ(p.expeditionMinutes,0);
    EXPECT_EQ(p.claimExpedition(99999), EXP_ITEM_NONE);
  }
  for (uint8_t d=0;d<3;++d) {
    uint8_t threshold=d==0?10:d==1?15:20;
    for(uint8_t roll : {uint8_t(threshold-1),threshold}) {
      Pet p=hatchedPet(252); p.energy=100;
      EXPECT_TRUE(p.startExpedition(durations[d],1000,99,3,EXP_SITE_COAST,roll));
      EXPECT_EQ(p.expeditionBonusItem,roll<threshold?EXP_ITEM_TRAIN:EXP_ITEM_ENERGY);
    }
  }
  Pet p=hatchedPet(252);p.energy=100;
  EXPECT_TRUE(p.startExpedition(15,86300,99,3,EXP_SITE_VOLCANO,99));
  p.applyWalk(125,86350);p.lastSeenEpoch=86450;p.applyWalk(125,86450);
  EXPECT_EQ(p.expeditionSteps,250);
  p.trAtk=p.trDef=p.trSpe=100;p.energy=90;
  EXPECT_TRUE(p.claimExpedition(p.expeditionEndEpoch)!=EXP_ITEM_NONE); EXPECT_EQ(p.energy,100);

  // Public 1.36.1 snapshot had no Hoenn fields and no appended walking fields.
  uint8_t bytes[Pet::BACKUP_MAX_BYTES];size_t n=p.exportBackup(bytes,sizeof(bytes));
  std::vector<uint8_t> legacy(bytes,bytes+n-4);
  legacy.erase(legacy.begin()+35,legacy.begin()+37);
  legacy[4]=1;legacy[5]=0;legacy[6]=legacy.size()&255;legacy[7]=legacy.size()>>8;
  memset(legacy.data()+8,0,4);uint32_t hash=2166136261UL;
  for(uint8_t b:legacy)hash=(hash^b)*16777619UL;
  memcpy(legacy.data()+8,&hash,4);Pet old;
  EXPECT_TRUE(old.importBackup(legacy.data(),legacy.size()));EXPECT_EQ(old.expeditionMinutes,0);
  legacy.back()^=1;EXPECT_TRUE(!old.importBackup(legacy.data(),legacy.size()));
  Pet late=hatchedPet(252);late.energy=100;
  EXPECT_TRUE(late.startExpedition(15,1000,99,3,EXP_SITE_COAST,99));
  late.applyWalk(500,1900);EXPECT_EQ(late.expeditionSteps,0);
  late.applyWalk(250,1899);late.itemCounts[EXP_ITEM_ENERGY]=EXP_ITEM_MAX;late.energy=95;
  EXPECT_TRUE(late.claimExpedition(1900)!=EXP_ITEM_NONE);EXPECT_EQ(late.energy,100);
  // A newer/unknown backup version (5+) is rejected even with a correct checksum.
  n=p.exportBackup(bytes,sizeof(bytes)); bytes[4]=5; bytes[5]=0;
  memset(bytes+8,0,4); hash=2166136261UL;
  for(size_t i=0;i<n;++i) hash=(hash^bytes[i])*16777619UL;
  memcpy(bytes+8,&hash,4);
  EXPECT_TRUE(!old.importBackup(bytes,n));
  Pet blocked=hatchedPet(252); blocked.energy=100;
  EXPECT_TRUE(blocked.startExpedition(15,1000,99,3,EXP_SITE_COAST,99));
  blocked.applyWalk(250,1100);
  blocked.itemCounts[blocked.expeditionRewardItem]=EXP_ITEM_MAX;
  EXPECT_EQ(blocked.claimExpedition(1900),EXP_ITEM_NONE);
  EXPECT_TRUE(blocked.expeditionWalkBonusEarned());
  blocked.itemCounts[blocked.expeditionRewardItem]--;
  EXPECT_TRUE(blocked.claimExpedition(1900)!=EXP_ITEM_NONE);
  EXPECT_EQ(blocked.claimExpedition(1900),EXP_ITEM_NONE);
}

static void testClockJumpBackKeepsTripAndStreak() {
  const uint32_t dec = 1797984000UL;  // 2026-12-23
  Pet pet = hatchedPet(252);
  pet.energy = 100;
  pet.setClock(dec);
  EXPECT_TRUE(pet.startExpedition(15, dec, 99, 3, EXP_SITE_COAST, 99));
  pet.setClock(dec + 300);
  PetTestAccess::prefs(pet).putBool("init", true);
  Pet running, done, stuck;
  for (Pet *p : { &running, &done, &stuck }) PetTestAccess::prefs(*p) = PetTestAccess::prefs(pet);

  running.begin();  // flat battery: the clock starts again in January
  running.syncClock(CLOCK_START);
  EXPECT_EQ(running.expeditionEndEpoch, CLOCK_START + 600);
  running.noteClock(CLOCK_START + 600);
  EXPECT_TRUE(running.claimExpedition(CLOCK_START + 600) != EXP_ITEM_NONE);

  done.begin();
  done.syncClock(dec + 3600);
  done.setClock(CLOCK_START);  // finished before the jump: still finished
  EXPECT_TRUE(done.expeditionReady(CLOCK_START));

  PetTestAccess::prefs(stuck).putUInt("seen", CLOCK_START);  // saved by an older version after the jump
  stuck.begin();
  stuck.syncClock(CLOCK_START + 60);
  EXPECT_EQ(stuck.expeditionEndEpoch, CLOCK_START + 60 + 900);

  Pet forward = hatchedPet(252);
  forward.energy = 100;
  forward.setClock(dec);
  EXPECT_TRUE(forward.startExpedition(15, dec, 99, 3, EXP_SITE_COAST, 99));
  forward.noteClock(dec + 30);
  EXPECT_EQ(forward.expeditionEndEpoch, dec + 900);

  Pet cared = hatchedPet(4);
  cared.setClock(dec);
  cared.caress();
  cared.setClock(dec + 86400);
  cared.caress();
  EXPECT_EQ(cared.streak, 2);
  cared.setClock(CLOCK_START);
  cared.caress();
  EXPECT_EQ(cared.streak, 2);
  cared.setClock(CLOCK_START + 86400);
  cared.caress();
  EXPECT_EQ(cared.streak, 3);
  for (int i = 0; i < 5; i++) {  // back and forth across midnight earns nothing
    cared.setClock(CLOCK_START + 86400 - 600);
    cared.caress();
    cared.setClock(CLOCK_START + 86400 + 300);
    cared.caress();
  }
  EXPECT_EQ(cared.streak, 3);
}

static void testClockSetBackAcrossMidnightKeepsSteps() {
  const uint32_t midnight = 1797984000UL + 86400;
  Pet pet = hatchedPet(7);
  pet.setClock(midnight + 300);
  pet.applyWalk(1000);
  const uint8_t snacks = pet.itemCounts[EXP_ITEM_SNACK];
  EXPECT_TRUE(pet.stepGoalComplete(0));

  pet.setClock(midnight - 600);
  EXPECT_EQ(pet.stepsToday, 1000U);
  EXPECT_TRUE(pet.stepGoalComplete(0));
  pet.applyWalk(100);
  EXPECT_EQ(pet.stepsToday, 1100U);
  EXPECT_EQ(pet.itemCounts[EXP_ITEM_SNACK], snacks);  // the same steps are not paid twice

  pet.setClock(midnight + 60);  // the real midnight still starts a new day
  EXPECT_EQ(pet.stepsToday, 0U);
  EXPECT_TRUE(!pet.stepGoalComplete(0));
  EXPECT_EQ(pet.stepsTotal, 1100U);
}

static void testSingleWrongClockReadingIsIgnored() {
  const uint32_t start = 1797984000UL + 12 * 3600;
  for (uint32_t wrong : { start + 3600, start + 40 * 86400, start - 3600, CLOCK_START }) {
    Pet pet = hatchedPet(252);
    pet.energy = 100;
    pet.setClock(start);
    pet.applyWalk(500);
    EXPECT_TRUE(pet.startExpedition(15, start, 99, 3, EXP_SITE_COAST, 99));
    pet.noteClock(start + 60);
    pet.noteClock(wrong);
    pet.update(millis());
    EXPECT_TRUE(pet.expeditionActive(pet.lastSeenEpoch));
    pet.noteClock(start + 120);
    pet.update(millis());
    EXPECT_EQ(pet.expeditionEndEpoch, start + 900);
    EXPECT_TRUE(pet.expeditionActive(start + 899));
    EXPECT_EQ(pet.stepsToday, 500U);
  }

  // A jump that the next reading confirms is real, and the trip keeps the time it had left.
  Pet moved = hatchedPet(252);
  moved.energy = 100;
  moved.setClock(start);
  EXPECT_TRUE(moved.startExpedition(15, start, 99, 3, EXP_SITE_COAST, 99));
  moved.noteClock(CLOCK_START);
  moved.noteClock(CLOCK_START + 60);
  EXPECT_EQ(moved.lastSeenEpoch, CLOCK_START + 60);
  EXPECT_EQ(moved.expeditionEndEpoch, CLOCK_START + 60 + 900);
  moved.noteClock(start);
  moved.noteClock(start + 60);
  EXPECT_EQ(moved.lastSeenEpoch, start + 60);
}

static void testNearestTimeOfDay() {
  const uint32_t day = 1797984000UL;
  EXPECT_EQ(nearestTimeOfDay(day + 23 * 3600 + 50 * 60, 0, 5), day + 86400 + 300);
  EXPECT_EQ(nearestTimeOfDay(day + 300, 23, 50), day - 600);
  EXPECT_EQ(nearestTimeOfDay(day + 12 * 3600, 13, 0), day + 13 * 3600);
  EXPECT_EQ(nearestTimeOfDay(CLOCK_START + 60, 18, 0), CLOCK_START + 18 * 3600);  // first setup keeps the date
}

static void testTrainerNameIsSanitizedPersistedAndOutsideBackup() {
  Pet p;
  p.begin();  // zaklada save w NVS (stub), potem zapis/odczyt dziala jak na sprzecie
  EXPECT_TRUE(!p.hasTrainer());
  p.setTrainer("ash ketchum xyz");  // male litery, spacja, limit 10
  EXPECT_TRUE(std::strcmp(p.trainer, "ASHKETCHUM") == 0);
  p.setTrainer("1234 !@#");  // same niedozwolone znaki: nick pusty
  EXPECT_TRUE(!p.hasTrainer());
  p.setTrainer("-.-");  // bez litery: nick niewazny
  EXPECT_TRUE(!p.hasTrainer());
  EXPECT_TRUE(trainerNameHasLetter("a-") && !trainerNameHasLetter("-.") && !trainerNameHasLetter(""));
  p.setTrainer("RED.-1");
  EXPECT_TRUE(std::strcmp(p.trainer, "RED.-") == 0);
  p.trainer[0] = 0;  // prefs to pole instancji: wczytujemy z tego samego NVS
  p.begin();
  EXPECT_TRUE(std::strcmp(p.trainer, "RED.-") == 0);
  // import kopii zapasowej nie rusza nicku trenera (poza struktura backupu)
  Pet other;
  uint8_t blob[Pet::BACKUP_MAX_BYTES] = {};
  size_t size = other.exportBackup(blob, sizeof(blob));
  EXPECT_TRUE(p.importBackup(blob, size));
  EXPECT_TRUE(std::strcmp(p.trainer, "RED.-") == 0);
}

static void reloadFromNvs(Pet &p) {
  p.trainerStats = TrainerStats();
  p.farmGuard = FarmGuard();
  for (PvpHistoryEntry &e : p.pvpHistory) e = PvpHistoryEntry();
  p.begin();
}

static void testTrainerStatsPersistAndSurviveBackupImport() {
  Pet p;
  p.begin();
  EXPECT_EQ(p.trainerStats.level, 1);
  p.trainerStats.progress = 11;
  TrainerAward award = p.recordPvpMatch(PVP_WIN, "rival x!", 8, 9, 0xABCDu, 10000);
  EXPECT_TRUE(award.applied);
  EXPECT_EQ(award.levelsGained, 1);
  TrainerAward blocked = p.recordPvpMatch(PVP_LOSS, "RIVAL", 5, 1, 0xABCDu, 10100);  // ta sama godzina
  EXPECT_TRUE(!blocked.applied);
  EXPECT_TRUE(blocked.blocked);
  p.recordPvpMatch(PVP_ABORTED, "RIVAL", 5, 1, 0x1u, 10200);  // nic nie zmienia
  // zablokowany mecz nie odswieza cooldownu: godzina liczy sie od ostatnich PRZYZNANYCH punktow
  EXPECT_TRUE(farmGuardAllows(p.farmGuard, 0xABCDu, 10000 + FARM_COOLDOWN_SEC));

  reloadFromNvs(p);
  EXPECT_EQ(p.trainerStats.level, 2);
  EXPECT_EQ(p.trainerStats.progress, 4);
  EXPECT_EQ(p.trainerStats.wins, 1);
  EXPECT_EQ(p.trainerStats.losses, 1);
  EXPECT_EQ(p.trainerStats.matchSeq, 2u);
  EXPECT_TRUE(!farmGuardAllows(p.farmGuard, 0xABCDu, 10300));
  EXPECT_EQ(p.pvpHistory[0].seq, 2u);
  EXPECT_EQ(p.pvpHistory[1].seq, 1u);
  EXPECT_TRUE(std::strcmp(p.pvpHistory[1].nick, "RIVALX") == 0);  // nick sanityzowany

  Pet other;
  uint8_t blob[Pet::BACKUP_MAX_BYTES] = {};
  size_t size = other.exportBackup(blob, sizeof(blob));
  EXPECT_TRUE(p.importBackup(blob, size));
  reloadFromNvs(p);
  EXPECT_EQ(p.trainerStats.level, 2);
  EXPECT_EQ(p.trainerStats.matchSeq, 2u);
}

static void testRecordPvpMatchDistrustsNetworkInput() {
  Pet p;
  p.begin();
  // poziom spoza zakresu jest przycinany, nick bez NUL czytany tylko do podanej dlugosci
  const char raw[16] = {'a', 'b', 'c', 'd', 'e', 'f', 'g', 'h', 'i', 'j', 'k', 'l', 'm', 'n', 'o', 'p'};
  p.recordPvpMatch(PVP_WIN, raw, 3, 255, 1, 10000);
  EXPECT_EQ(p.pvpHistory[0].oppLevel, TRAINER_LEVEL_MAX);
  EXPECT_TRUE(std::strcmp(p.pvpHistory[0].nick, "ABC") == 0);
  p.recordPvpMatch(PVP_WIN, "123 !!", 6, 0, 2, 10000);
  EXPECT_EQ(p.pvpHistory[0].oppLevel, 1);
  EXPECT_TRUE(std::strcmp(p.pvpHistory[0].nick, PVP_NICK_UNKNOWN) == 0);
  // nick bez litery w zapisie (po zmianie recznej NVS) wraca jako "???" po wczytaniu
  std::strcpy(p.pvpHistory[1].nick, "-.-");
  PetTestAccess::save(p);
  reloadFromNvs(p);
  EXPECT_TRUE(std::strcmp(p.pvpHistory[1].nick, PVP_NICK_UNKNOWN) == 0);
}

static void testPvpFarmGuardWithBadClock() {
  Pet p;
  p.begin();
  EXPECT_TRUE(!p.recordPvpMatch(PVP_WIN, "X", 1, 1, 9, 0).applied);       // RTC niewazny
  EXPECT_TRUE(p.recordPvpMatch(PVP_WIN, "X", 1, 1, 9, 100000).applied);
  TrainerAward back = p.recordPvpMatch(PVP_WIN, "X", 1, 1, 9, 50000);     // zegar cofniety
  EXPECT_TRUE(back.blocked);
  EXPECT_TRUE(p.recordPvpMatch(PVP_WIN, "X", 1, 1, 9, 50000 + FARM_COOLDOWN_SEC).applied);
  EXPECT_EQ(p.trainerStats.wins, 4);  // zablokowane mecze nadal licza sie do W
}

static void testTrainerStatsDefaultsForOldSaveAndGarbageBlobs() {
  Pet p;
  p.begin();
  p.recordPvpMatch(PVP_WIN, "A", 1, 5, 7, 5000);
  for (const char *k : {"tlvl", "tprog", "twin", "tlos", "tdrw", "tseq", "tfarm", "thist"}) PetTestAccess::prefs(p).remove(k);
  reloadFromNvs(p);  // stary save bez kluczy
  EXPECT_EQ(p.trainerStats.level, 1);
  EXPECT_EQ(p.trainerStats.progress, 0);
  EXPECT_EQ(p.trainerStats.matchSeq, 0u);
  EXPECT_EQ(p.pvpHistory[0].seq, 0u);
  EXPECT_TRUE(farmGuardAllows(p.farmGuard, 7, 5001));

  PetTestAccess::prefs(p).putUChar("tlvl", 0);
  PetTestAccess::prefs(p).putUShort("tprog", 999);
  const uint8_t junk[7] = {1, 2, 3, 4, 5, 6, 7};
  PetTestAccess::prefs(p).putBytes("thist", junk, sizeof(junk));  // zla dlugosc
  PetTestAccess::prefs(p).putBytes("tfarm", junk, sizeof(junk));
  reloadFromNvs(p);
  EXPECT_EQ(p.trainerStats.level, 1);
  EXPECT_EQ(p.trainerStats.progress, 0);
  EXPECT_EQ(p.pvpHistory[0].seq, 0u);
  EXPECT_TRUE(p.pvpHistory[0].result <= PVP_ABORTED);

  uint8_t big[sizeof(p.pvpHistory) + 40];
  memset(big, 0xFF, sizeof(big));
  PetTestAccess::prefs(p).putBytes("thist", big, sizeof(big));  // za dluga: bez przepelnienia bufora
  reloadFromNvs(p);
  for (const PvpHistoryEntry &e : p.pvpHistory) EXPECT_TRUE(e.oppLevel <= TRAINER_LEVEL_MAX && e.nick[PVP_NICK_MAX] == 0);
}

static void testPvpQuitFlagPenalizesAfterRestart() {
  Pet p;
  p.begin();
  p.trainerStats.level = 3; p.trainerStats.progress = 5;
  PetTestAccess::save(p);
  p.pvpBattleBegin();
  p.pvpBattleBegin();                                   // wielokrotne begin: bez kary
  EXPECT_EQ(p.trainerStats.progress, 5);
  reloadFromNvs(p);                                     // "restart" w trakcie walki
  EXPECT_EQ(p.trainerStats.progress, 5 - PVP_QUIT_PENALTY);
  EXPECT_EQ(p.trainerStats.level, 3);
  EXPECT_TRUE(!PetTestAccess::prefs(p).isKey(PVP_BATTLE_KEY));
  reloadFromNvs(p);                                     // flaga skasowana: bez drugiej kary
  EXPECT_EQ(p.trainerStats.progress, 5 - PVP_QUIT_PENALTY);

  p.pvpBattleBegin();
  p.pvpBattleEnd();                                     // poprawny koniec: bez kary
  reloadFromNvs(p);
  EXPECT_EQ(p.trainerStats.progress, 5 - PVP_QUIT_PENALTY);

  EXPECT_TRUE(!p.recordPvpQuit());                      // bez flagi: bez kary
  EXPECT_EQ(p.trainerStats.progress, 5 - PVP_QUIT_PENALTY);

  p.pvpBattleBegin();
  EXPECT_TRUE(p.recordPvpQuit());                       // swiadome wyjscie w walce
  EXPECT_EQ(p.trainerStats.progress, 5 - 2 * PVP_QUIT_PENALTY);
  EXPECT_TRUE(!PetTestAccess::prefs(p).isKey(PVP_BATTLE_KEY));
  EXPECT_TRUE(!p.recordPvpQuit());                      // druga kara za te sama walke: nie
  reloadFromNvs(p);                                     // restart po quit: bez kary, kara zapisana
  EXPECT_EQ(p.trainerStats.progress, 5 - 2 * PVP_QUIT_PENALTY);
  EXPECT_EQ(p.trainerStats.wins, 0);
}

static void testPvpMatchResultClearsBattleFlag() {
  Pet p;
  p.begin();
  p.trainerStats.level = 3; p.trainerStats.progress = 5;
  PetTestAccess::save(p);
  p.pvpBattleBegin();
  p.recordPvpMatch(PVP_WIN, "X", 1, 1, 9, 100000);
  EXPECT_TRUE(!PetTestAccess::prefs(p).isKey(PVP_BATTLE_KEY));
  uint16_t afterWin = p.trainerStats.progress;
  EXPECT_TRUE(!p.recordPvpQuit());                      // wyjscie z ekranu wyniku: bez kary
  reloadFromNvs(p);                                     // restart po wyniku: bez kary
  EXPECT_EQ(p.trainerStats.progress, afterWin);
}

static void testPvpQuitFlagClearedByImportAndWipe() {
  Pet p;
  p.begin();
  uint8_t blob[Pet::BACKUP_MAX_BYTES];
  size_t n = p.exportBackup(blob, sizeof(blob));
  p.pvpBattleBegin();
  EXPECT_TRUE(p.importBackup(blob, n));
  EXPECT_TRUE(!PetTestAccess::prefs(p).isKey(PVP_BATTLE_KEY));
  p.pvpBattleBegin();
  p.factoryReset();
  EXPECT_TRUE(!PetTestAccess::prefs(p).isKey(PVP_BATTLE_KEY));
}

// Kontrakt walidator <-> Pet::calcStat: kazda legalna statystyka Peta miesci sie w pvpStatRange.
static void testPvpStatRangeCoversPetStats() {
  const uint8_t genes[] = {90, 100, 110};
  const uint8_t trainings[] = {0, 55, 100};
  const uint8_t levels[] = {1, 16, 50, 100};
  for (int dex = 1; dex <= DEX_COUNT; dex++) {
    for (uint8_t lvl : levels) {
      for (uint8_t g : genes) {
        for (uint8_t tr : trainings) {
          Pet pet = hatchedPet(4);
          pet.speciesId = dex;
          pet.ageMinutes = (uint32_t)(lvl - 1) * MINUTES_PER_LEVEL;
          pet.geneAtk = pet.geneDef = pet.geneSpe = g;
          pet.trAtk = pet.trDef = pet.trSpe = tr;
          PvpStatRange a = pvpStatRange(DEX_TBL[dex].bAtk, pet.level());
          PvpStatRange d = pvpStatRange(DEX_TBL[dex].bDef, pet.level());
          PvpStatRange e = pvpStatRange(DEX_TBL[dex].bSpe, pet.level());
          bool ok = pet.atkStat() >= a.lo && pet.atkStat() <= a.hi && pet.defStat() >= d.lo &&
                    pet.defStat() <= d.hi && pet.speStat() >= e.lo && pet.speStat() <= e.hi;
          if (!ok) {
            std::cerr << "FEHLER: pvpStatRange nie obejmuje statystyk dex " << dex << " lvl " << +lvl << "\n";
            failures++;
            return;
          }
        }
      }
    }
  }
}

static void testPvpBadgesPersistAndStayOutsideBackup() {
  Pet p;
  p.begin();
  EXPECT_TRUE(p.recordPvpMatch(PVP_WIN, "RIVAL", 5, 7, 0xBEEFu, 20000, true).applied);
  EXPECT_EQ(p.pvpBadges[0].deviceId, 0xBEEFu);
  EXPECT_EQ(p.pvpBadges[0].wins, 1);
  EXPECT_TRUE(!p.recordPvpMatch(PVP_WIN, "RIVAL", 5, 7, 0xBEEFu, 20100, true).applied);  // FarmGuard: bez odznaki
  EXPECT_EQ(p.pvpBadges[0].wins, 1);
  p.recordPvpMatch(PVP_WIN, "WALKOVER", 8, 7, 0xCAFEu, 20200, false);                    // walkower: bez odznaki
  EXPECT_EQ(p.pvpBadges[1].deviceId, 0u);

  reloadFromNvs(p);
  EXPECT_EQ(p.pvpBadges[0].deviceId, 0xBEEFu);
  EXPECT_TRUE(std::strcmp(p.pvpBadges[0].nick, "RIVAL") == 0);

  uint8_t blob[Pet::BACKUP_MAX_BYTES] = {};
  size_t size = p.exportBackup(blob, sizeof(blob));
  Pet other;
  other.begin();
  EXPECT_TRUE(other.importBackup(blob, size));
  EXPECT_EQ(other.pvpBadges[0].deviceId, 0u);                 // backup nie niesie odznak
  Pet keeper;
  keeper.begin();
  keeper.recordPvpMatch(PVP_WIN, "KEEP", 4, 3, 0x77u, 30000, true);
  Pet source;
  size = source.exportBackup(blob, sizeof(blob));
  EXPECT_TRUE(keeper.importBackup(blob, size));
  EXPECT_EQ(keeper.pvpBadges[0].deviceId, 0x77u);             // import backupu nie kasuje odznak
}

static void testFixedPet() {
  Pet p;
  p.begin();
  p.chooseStarter(387);
  PetSlot a = makeFreshSlot(387, false, false, 41, 10, 10, 10);
  a.weight = 37;
  a.ageMinutes = 87;
  p.restore(a);
  PetTestAccess::prefs(p).putUInt("fixedPet", 41);
  p.begin();
  EXPECT_TRUE(p.statsLocked());
  EXPECT_EQ(p.weight, 37);
  EXPECT_EQ(p.level(), 2);
  EXPECT_EQ(p.naturalAtk(), 58);
  p.setClock(1700000000);
  p.syncClock(1700007200);
  EXPECT_EQ(p.level(), 4);
  EXPECT_EQ(p.atkStat(), 200);
  EXPECT_EQ(p.defStat(), 200);
  EXPECT_EQ(p.speStat(), 200);
  EXPECT_EQ(p.fullness + p.energy + p.joy + p.hygiene + p.bond, 500);
  PetSlot other = a;
  other.uid++;
  p.restore(other);
  EXPECT_TRUE(!p.statsLocked());
  EXPECT_EQ(p.fullness, 80);
  p.restore(a);
  EXPECT_TRUE(p.statsLocked());
  PetTestAccess::prefs(p).clear();
  p.begin();
  p.restore(a);
  EXPECT_TRUE(!p.statsLocked());
}

static void testSnackMenu() {
  const int food[]={24,40,14,0}, fun[]={12,0,20,0}, power[]={0,10,0,14};  // water stops at the cap
  for (int i=0;i<snacks::Count;i++){
    Pet pet; pet.begin(); pet.chooseStarter(133);
    pet.eggTap(); pet.eggTap(); pet.eggTap();
    pet.fullness=pet.joy=pet.energy=10;
    auto uid=pet.uid;
    EXPECT_TRUE(pet.feedSnack(i));
    EXPECT_EQ(pet.fullness,10+food[i]);
    EXPECT_EQ(pet.energy,10+power[i]);
    EXPECT_EQ(pet.joy,10+fun[i]);
    EXPECT_EQ(pet.uid,uid);
    EXPECT_TRUE(pet.eating());
    Pet loaded;
    PetTestAccess::prefs(loaded)=PetTestAccess::prefs(pet);
    loaded.begin();
    EXPECT_EQ(loaded.fullness,pet.fullness);
    EXPECT_EQ(loaded.joy,pet.joy);
    EXPECT_EQ(loaded.energy,pet.energy);
    for(int again=0;again<20;++again) pet.feedSnack(i);
    EXPECT_TRUE(!pet.restedForWildBattle());  // no amount of food replaces sleep
    pet.fullness=pet.energy=pet.joy=99;
    EXPECT_TRUE(pet.feedSnack(i));
    EXPECT_EQ(pet.energy,99);
    EXPECT_TRUE(pet.fullness<=100 && pet.energy<=100 && pet.joy<=100);
    EXPECT_TRUE(!pet.feedSnack(255));
    pet.sleeping=true;
    EXPECT_TRUE(!pet.feedSnack(i));
    Pet egg;
    EXPECT_TRUE(!egg.feedSnack(i));
  }
}

int main() {
  testSnackMenu();
  testFixedPet();
  testPvpStatRangeCoversPetStats();
  testPvpBadgesPersistAndStayOutsideBackup();
  testPvpQuitFlagPenalizesAfterRestart();
  testPvpMatchResultClearsBattleFlag();
  testPvpQuitFlagClearedByImportAndWipe();
  testTrainerStatsPersistAndSurviveBackupImport();
  testRecordPvpMatchDistrustsNetworkInput();
  testPvpFarmGuardWithBadClock();
  testTrainerStatsDefaultsForOldSaveAndGarbageBlobs();
  testClockJumpBackKeepsTripAndStreak();
  testClockSetBackAcrossMidnightKeepsSteps();
  testSingleWrongClockReadingIsIgnored();
  testNearestTimeOfDay();
  testTrainerNameIsSanitizedPersistedAndOutsideBackup();
  testExpeditionWalkingBonus();
  testEggHatchesChosenStarter();
  testStarterPickerStopsTime();
  testChoiceReplacesCreatureHatchedBehindPicker();
  testPowerCutDuringStarterChoice();
  testCaughtShinyStaysAfterUnchosenHatch();
  testBattleStatsUseBaseGenesLevelAndTraining();
  testEvolutionRequiresLevelAndHealthyStats();
  testEvolveOfferStaysWhenStatsDipAndIsAskedOnce();
  testDeclinedEvolutionSurvivesSwapAndEndsWithTheForm();
  testGolbatShowsEvolveCtaWithoutBond();
  testCareMistakeDelaysEvolution();
  testTrainingRewardsClampAndAffectNeeds();
  testCatchRewardTrainsSpeedAndRecord();
  testMemoRewardTrainsDefenseAndRecord();
  testChessRewardByResultAndLevel();
  testRaceRewardStaysModestAndKeepsRecord();
  testCleanRewardImprovesHygieneAndRecord();
  testTypeRewardTrainsAttackAndRecord();
  testPetEventsRewardAndClamp();
  testPetEventsBlockedForEggAndCeremony();
  testPersonalityIsDerivedWithoutMutating();
  testDailyGoalsProgressAndReset();
  testDailyBattleGoalCompletesOnWinOnly();
  testCaughtDexIsSeparateFromRaisedDex();
  testCaughtPokemonAdvanceDailyCatchGoal();
  testDexRewardsApplyOnceAndCap();
  testCollectionRanksAndFrameSelection();
  testSpeciesChirpProfilesAreValidAndIndividual();
  testPetInteractionCooldownAndPersonalityBonus();
  testNewPetResetsInteractionAndDecisionDeferrals();
  testLevelCapsAtOneHundred();
  testCeremonyCompletesToNewEgg();
  testDeadlineHelpersHandleMillisRollover();
  testCatchRing();
  testRespectCatchHasNoCareReward();
  testCareBonusCapsStreakContribution();
  testFarewellAndRunawayReadiness();
  testBattleRewardsAndProgression();
  testWildBattlesAndThrowsCostEnergy();
  testExpeditionStartAndClaim();
  testTrainRewardAfterFullTraining();
  testHoennExpeditionSitesSealsAndMedal();
  testExpeditionRequirementsAndTrainingChances();
  testExpeditionItemsCapAndConsumeSafely();
  testExpeditionHudStates();
  testDayphaseHelpers();
  testNightHungerDropsSlowerWhenAwake();
  testOfflineNightHungerUsesHourOfEachMinute();
  testShakePlayHasCooldownAndDailyCap();
  testWalkingDoesNotSaveEveryStep();
  testWalkGivesCappedJoyAndBond();
  testStepCounterRewardsAndDailyReset();
  testStepCounterWorksForEggAndShinyCatchRegistration();
  testMorningGreetingOncePerDay();
  testGen2EvolutionBranches();
  testGen2StarterFamiliesAndDexCompletion();
  testGen3DataAndEvolutionBranches();
  testBackupsWithOldDexBitmaps();
  testThumbBlobValidation();
  testSaveBackupRoundTripAndValidation();

  if (failures) {
    std::cerr << failures << " Testfehler\n";
    return EXIT_FAILURE;
  }

  std::cout << "Alle pet.cpp-Tests bestanden\n";
  return EXIT_SUCCESS;
}
