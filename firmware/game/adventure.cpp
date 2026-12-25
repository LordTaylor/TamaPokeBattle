#include "adventure.h"
#include <string.h>

namespace {
constexpr uint16_t EGG_GOALS[3] = { 500, 1500, 3000 };
constexpr uint8_t CHAIN_MAX = 99;
constexpr uint16_t CHAIN_UNIT = 2, CHAIN_BONUS_MAX = 40;  // razem z krokami (najwyzej 40) daje 80/4096
constexpr uint16_t CHAMPION_BIT = 1 << league::FINAL;

template <typename T>
bool readBlob(Preferences &nvs, const char *key, T &out) {
  T raw;
  if (!nvs.isKey(key) || nvs.getBytesLength(key) != sizeof(raw) || nvs.getBytes(key, &raw, sizeof(raw)) != sizeof(raw)) return false;
  memcpy(&out, &raw, sizeof(raw));
  return true;
}

struct GoalRow { uint32_t target; uint8_t companion; };
constexpr GoalRow GOALS[GOAL_COUNT] = {
  { 10, COMP_FLOWER }, { 50, COMP_NONE }, { 150, COMP_NONE },
  { 10000, COMP_FLAG }, { 50000, COMP_NONE }, { 5, COMP_NONE },
  { 7, COMP_NONE }, { 100, COMP_NONE }, { 5, COMP_BALLOON },
  { 1, COMP_STAR }, { 4, COMP_BOW }, { 1, COMP_GLASSES },
};

uint8_t countBits(uint16_t v) {
  uint8_t n = 0;
  for (; v; v &= v - 1) n++;
  return n;
}
}  // namespace

void Adventure::begin() {
  travel = nvs.getUChar("trvl", 0);
  if (travel > AREA_COUNT) travel = 0;
  if (!readBlob(nvs, "incub", egg) || egg.version != 1 || egg.tier > 2 || egg.species < 1 || egg.species > PET_COUNT || !egg.uid) egg = {};
  if (!readBlob(nvs, "bag2", bag)) memset(bag, 0, sizeof(bag));
  for (uint8_t &n : bag) if (n > BAG_MAX) n = BAG_MAX;
  if (!readBlob(nvs, "chain", row) || row.species < 1 || row.species > PET_COUNT) row = { 0, 0, row.best };
  if (!readBlob(nvs, "owed", owed)) memset(owed, 0, sizeof(owed));
  payOwed();
  readBlob(nvs, "album", album);
  readBlob(nvs, "world", world);
  giftDay = nvs.getUInt("gifday", 0);
  rewardId = nvs.getUInt("rwdid", 0);
}

bool Adventure::travelTo(uint8_t next) {
  if (next > AREA_COUNT) return false;
  if (next == travel) return true;
  if (nvs.putUChar("trvl", next) != 1) return false;
  travel = next;
  return true;
}

encounter::Context Adventure::context(uint32_t epoch, uint8_t phase) const {
  encounter::Context c;
  c.region = travel;
  c.phase = phase;
  c.weather = encounter::weatherAt(epoch, travel);
  c.chain = row.count ? row.species : 0;
  return c;
}

// --- inkubator ---

uint16_t Adventure::goalOf(uint8_t tier) { return EGG_GOALS[tier > 2 ? 2 : tier]; }

uint16_t Adventure::stepsLeft() const {
  const uint16_t goal = goalOf(egg.tier);
  return egg.steps >= goal ? 0 : goal - egg.steps;
}

bool Adventure::saveEgg() {
  unsavedSteps = 0;
  if (!egg.version) return !nvs.isKey("incub") || nvs.remove("incub");
  return nvs.putBytes("incub", &egg, sizeof(egg)) == sizeof(egg);
}

bool Adventure::startEgg(uint8_t tier, uint32_t uid, uint32_t speciesRoll, uint8_t rarityRoll, bool shiny, const uint8_t (&genes)[3]) {
  if (eggPresent() || tier > 2 || !uid) return false;
  egg = {};
  egg.version = 1;
  egg.tier = tier;
  egg.region = travel;
  egg.shiny = shiny;
  egg.species = encounter::pickEgg(travel, tier, speciesRoll, rarityRoll);
  memcpy(egg.genes, genes, sizeof(egg.genes));
  egg.uid = uid;
  if (saveEgg()) return true;
  egg = {};
  return false;
}

bool Adventure::walk(uint16_t steps) {
  if (!steps || !eggPresent() || eggReady()) return false;
  const uint32_t before = egg.steps, sum = before + steps;
  egg.steps = sum > goalOf(egg.tier) ? goalOf(egg.tier) : (uint16_t)sum;
  unsavedSteps = sum - before > 0xFFFFu - unsavedSteps ? 0xFFFF : (uint16_t)(unsavedSteps + (sum - before));
  if (!eggReady()) return false;
  saveEgg();  // gotowe jajko musi przetrwac zanik zasilania
  return true;
}

void Adventure::flush() {
  if (unsavedSteps) saveEgg();
}

Adventure::Hatch Adventure::hatch(PetTeam &team, Pokebox &box, PetSlot &out) {
  if (!eggReady()) return HATCH_NOT_READY;
  out = makeFreshSlot(egg.species, egg.shiny, false, egg.uid, egg.genes[0], egg.genes[1], egg.genes[2]);
  Hatch where;
  // zasilanie moglo zniknac miedzy zapisem stworka a oproznieniem inkubatora
  if (team.activeUid() == egg.uid || team.hasUid(egg.uid)) where = HATCH_TEAM;
  else if (box.find(egg.uid) >= 0) where = HATCH_BOX;
  else {
    const auto stored = pokebox_transfer::storeCaught(team, box, out);
    if (stored == pokebox_transfer::STORED_NONE) return HATCH_NO_ROOM;
    where = stored == pokebox_transfer::STORED_TEAM ? HATCH_TEAM : HATCH_BOX;
  }
  pet.registerCaught(egg.species, egg.shiny);
  const IncubatorEgg done = egg;
  egg = {};
  saveEgg();
  if (world.hatched < 0xFFFF) world.hatched++;
  saveWorld();
  note(ALBUM_HATCH, done.species);
  return where;
}

// --- plecak ---

bool Adventure::saveBag() { return nvs.putBytes("bag2", bag, sizeof(bag)) == sizeof(bag); }

bool Adventure::give(BagItem i, uint8_t n) {
  if (i >= BAG_COUNT || !n || bag[i] >= BAG_MAX) return false;
  const uint8_t before = bag[i];
  bag[i] = before + n > BAG_MAX ? BAG_MAX : before + n;
  if (saveBag()) return true;
  bag[i] = before;
  return false;
}

bool Adventure::take(BagItem i) {
  if (i >= BAG_COUNT || !bag[i]) return false;
  bag[i]--;
  if (!saveBag()) {
    bag[i]++;
    return false;
  }
  payOwed();
  return true;
}

// Jednorazowa nagroda nie moze przepasc: bez miejsca (albo bez zapisu) czeka, az zwolni sie miejsce
void Adventure::reward(BagItem i) {
  if (give(i) || owed[i] == 0xFF) return;
  owed[i]++;
  nvs.putBytes("owed", owed, sizeof(owed));
}

// Najpierw plecak, potem dlug: zanik zasilania w srodku moze dac przedmiot dwa razy, ale go nie zabierze
void Adventure::payOwed() {
  bool paid = false;
  for (uint8_t i = 0; i < BAG_COUNT; i++)
    while (owed[i] && give((BagItem)i)) owed[i]--, paid = true;
  if (paid) nvs.putBytes("owed", owed, sizeof(owed));
}

bool Adventure::use(BagItem i) {
  if (!items(i) || (i != BAG_TREAT && i != BAG_STONE)) return false;
  if (!(i == BAG_TREAT ? pet.wantsTreat() : pet.wantsStone()) || !take(i)) return false;
  if (i == BAG_TREAT) pet.eatTreat();
  else pet.useStone();
  return true;
}

// --- seria ---

void Adventure::met(int16_t species) {
  if (species < 1 || species > PET_COUNT) return;
  if (row.species != species) row = { species, 0, row.best };
  if (row.count < CHAIN_MAX) row.count++;
  if (row.count > row.best) row.best = row.count;
  nvs.putBytes("chain", &row, sizeof(row));
}

uint16_t Adventure::shinyBonus() const {
  if (row.count < 2) return 0;  // pojedyncze spotkanie to jeszcze nie seria
  const uint16_t bonus = (row.count - 1) * CHAIN_UNIT;
  return bonus > CHAIN_BONUS_MAX ? CHAIN_BONUS_MAX : bonus;
}

// --- zdarzenia ---

bool Adventure::saveWorld() { return nvs.putBytes("world", &world, sizeof(world)) == sizeof(world); }

void Adventure::note(AlbumKind kind, int16_t species) {
  memmove(album + 1, album, sizeof(album) - sizeof(album[0]));
  album[0].day = pet.lastSeenEpoch / 86400UL;
  album[0].species = species;
  album[0].region = travel;
  album[0].kind = kind;
  nvs.putBytes("album", album, sizeof(album));
}

uint8_t Adventure::albumCount() const {
  uint8_t n = 0;
  while (n < ALBUM_SIZE && album[n].kind != ALBUM_NONE && album[n].kind < ALBUM_KIND_COUNT) n++;
  return n;
}

void Adventure::caught(int16_t species, bool isNew, bool shiny) {
  if (shiny) note(ALBUM_SHINY, species);
  else if (isNew) note(ALBUM_NEW, species);
  if (!travel || (world.regionsSeen & (1 << travel))) return;
  world.regionsSeen |= (uint16_t)(1 << travel);
  saveWorld();
}

BagItem Adventure::battleLoot(uint8_t roll) {
  const BagItem item = roll < 20 ? BAG_GOOD_BALL : roll < 26 ? BAG_GREAT_BALL : roll < 34 ? BAG_TREAT : BAG_COUNT;
  return item != BAG_COUNT && give(item) ? item : BAG_COUNT;
}

void Adventure::leagueResult(uint8_t i, bool won, bool &firstWin) {
  firstWin = false;
  if (i >= league::CHALLENGES) return;
  uint16_t &counter = won ? world.leagueWins : world.leagueLosses;
  if (counter < 0xFFFF) counter++;
  firstWin = won && !(world.badges & (1 << i));
  if (firstWin) world.badges |= (uint16_t)(1 << i);
  saveWorld();
  if (!firstWin) return;
  reward(BAG_GREAT_BALL);
  if (i == league::FINAL || i % 2) reward(BAG_STONE);
  note(i == league::FINAL ? ALBUM_CHAMPION : ALBUM_BADGE, i);
}

// Wspolna gra: obie strony licza ten sam numer spotkania, wiec powtorzona wiadomosc nic nie daje
bool Adventure::firstReward(uint32_t id) {
  if (!id || id == rewardId || nvs.putUInt("rwdid", id) != sizeof(id)) return false;
  rewardId = id;
  return true;
}

bool Adventure::raidWon(uint32_t id, int16_t boss) {
  if (!firstReward(id)) return false;
  reward(BAG_GREAT_BALL);
  reward(BAG_STONE);
  if (world.raids < 0xFFFF) world.raids++;
  saveWorld();
  note(ALBUM_RAID, boss);
  return true;
}

bool Adventure::giftReceived(uint32_t id, BagItem item) {
  if (item >= BAG_COUNT || bag[item] >= BAG_MAX || !firstReward(id)) return false;
  give(item);
  if (world.gifts < 0xFFFF) world.gifts++;
  saveWorld();
  note(ALBUM_GIFT, item);
  return true;
}

void Adventure::giftSent(uint32_t day) {
  giftDay = day;
  nvs.putUInt("gifday", day);
}

// --- cele ---

uint32_t Adventure::goalTarget(Goal g) { return g < GOAL_COUNT ? GOALS[g].target : 1; }
uint8_t Adventure::goalCompanion(Goal g) { return g < GOAL_COUNT ? GOALS[g].companion : (uint8_t)COMP_NONE; }

uint32_t Adventure::goalProgress(Goal g) const {
  switch (g) {
    case GOAL_DEX10: case GOAL_DEX50: case GOAL_DEX150: return pet.knownDexCount();
    case GOAL_STEPS10K: case GOAL_STEPS50K: return pet.stepsTotal;
    case GOAL_REGIONS5: return countBits(world.regionsSeen);
    case GOAL_STREAK7: return pet.bestStreak > pet.streak ? pet.bestStreak : pet.streak;
    case GOAL_BOND: return pet.bond;
    case GOAL_HATCH5: return world.hatched;
    case GOAL_SHINY:
      for (uint8_t b : pet.dexShinyReg) if (b) return 1;
      return pet.eastDex[DEX_SHINY] ? 1 : 0;
    case GOAL_BADGES4: return countBits(world.badges & league::ALL_BADGES);
    case GOAL_CHAMPION: return world.badges & CHAMPION_BIT ? 1 : 0;
    default: return 0;
  }
}

bool Adventure::companionUnlocked(uint8_t id) const {
  if (id == COMP_NONE) return true;
  for (uint8_t g = 0; g < GOAL_COUNT; g++)
    if (GOALS[g].companion == id) return goalDone((Goal)g);
  return false;
}

Goal Adventure::nextGoal() const {
  Goal best = GOAL_COUNT;
  uint32_t bestPct = 0;
  for (uint8_t i = 0; i < GOAL_COUNT; i++) {
    const Goal g = (Goal)i;
    if (goalDone(g)) continue;
    const uint32_t pct = goalProgress(g) * 100UL / goalTarget(g);
    if (best == GOAL_COUNT || pct > bestPct) best = g, bestPct = pct;
  }
  return best;
}

Goal Adventure::checkGoals() {
  for (uint8_t i = 0; i < GOAL_COUNT; i++) {
    const Goal g = (Goal)i;
    if (goalDone(g) || goalProgress(g) < goalTarget(g)) continue;
    if (GOALS[g].companion == COMP_NONE && bag[BAG_STONE] >= BAG_MAX) continue;  // nagroda poczeka na miejsce
    world.goals |= (uint16_t)(1 << g);
    if (!saveWorld()) {
      world.goals &= (uint16_t)~(1 << g);
      return GOAL_COUNT;
    }
    if (GOALS[g].companion == COMP_NONE) give(BAG_STONE);
    note(ALBUM_GOAL, g);
    return g;
  }
  return GOAL_COUNT;
}
