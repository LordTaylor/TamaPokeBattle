#pragma once
#include <Preferences.h>
#include "encounter.h"
#include "league.h"
#include "pokebox_transfer.h"

// Podroze, inkubator, plecak na kule, seria spotkan, liga i album. Kazda czesc ma wlasny klucz NVS
// (backup_keys.h), wiec brak klucza = stan poczatkowy, a starsza gra po prostu ich nie widzi.
enum BagItem : uint8_t { BAG_GOOD_BALL, BAG_GREAT_BALL, BAG_TREAT, BAG_STONE, BAG_COUNT };
constexpr uint8_t BAG_MAX = 9;

enum AlbumKind : uint8_t {
  ALBUM_NONE, ALBUM_NEW, ALBUM_SHINY, ALBUM_HATCH, ALBUM_EVOLVE, ALBUM_BADGE, ALBUM_CHAMPION,
  ALBUM_TRADE, ALBUM_RAID, ALBUM_GIFT, ALBUM_GOAL, ALBUM_KIND_COUNT
};
constexpr uint8_t ALBUM_SIZE = 50;

enum Goal : uint8_t {
  GOAL_DEX10, GOAL_DEX50, GOAL_DEX150, GOAL_STEPS10K, GOAL_STEPS50K, GOAL_REGIONS5,
  GOAL_STREAK7, GOAL_BOND, GOAL_HATCH5, GOAL_SHINY, GOAL_BADGES4, GOAL_CHAMPION, GOAL_COUNT
};

#pragma pack(push, 1)
struct IncubatorEgg {
  uint8_t version;   // 1; 0 = pusty inkubator
  uint8_t tier;      // 0..2: 500, 1500, 3000 krokow
  uint8_t region;
  uint8_t shiny;
  int16_t species;   // wynik losowany raz, przy wkladaniu jajka
  uint8_t genes[3];
  uint8_t reserved;
  uint16_t steps;
  uint32_t uid;      // nadany raz: powtorzony odbior poznaje stworka po uid
};
struct Chain {
  int16_t species;   // 0 = brak serii
  uint8_t count, best;
};
struct AlbumEvent {
  uint32_t day;      // dzien wedlug zegara gry, 0 = nieznany
  int16_t species;   // przy odznace i celu: numer wyzwania lub celu
  uint8_t region;
  uint8_t kind;
};
struct WorldStats {
  uint16_t badges;       // bity 0..7 liderzy, 8 = final
  uint16_t leagueWins, leagueLosses;
  uint16_t hatched, raids, gifts;
  uint16_t regionsSeen;  // krainy, w ktorych cos zlapano podczas podrozy
  uint16_t goals;        // rozdane nagrody
};
#pragma pack(pop)
static_assert(sizeof(IncubatorEgg) == 16 && sizeof(Chain) == 4 && sizeof(AlbumEvent) == 8 && sizeof(WorldStats) == 16,
              "Stored in NVS and in TBK5 files");

class Adventure {
 public:
  Adventure(Preferences &nvs, Pet &pet) : nvs(nvs), pet(pet) {}
  void begin();   // po pet.begin()

  // --- podroz ---
  uint8_t region() const { return travel; }   // 0 = jak dawniej, wszystkie krainy
  bool travelTo(uint8_t region);
  encounter::Context context(uint32_t epoch, uint8_t phase) const;

  // --- inkubator ---
  static uint16_t goalOf(uint8_t tier);
  bool eggPresent() const { return egg.version == 1; }
  const IncubatorEgg &incubated() const { return egg; }
  uint16_t stepsLeft() const;
  bool eggReady() const { return eggPresent() && stepsLeft() == 0; }
  bool startEgg(uint8_t tier, uint32_t uid, uint32_t speciesRoll, uint8_t rarityRoll, bool shiny, const uint8_t (&genes)[3]);
  bool walk(uint16_t steps);  // true = jajko wlasnie doszlo do celu
  enum Hatch : uint8_t { HATCH_NOT_READY, HATCH_TEAM, HATCH_BOX, HATCH_NO_ROOM };
  Hatch hatch(PetTeam &team, Pokebox &box, PetSlot &out);

  // --- plecak ---
  uint8_t items(BagItem i) const { return i < BAG_COUNT ? bag[i] : 0; }
  bool give(BagItem i, uint8_t n = 1);  // false = pelno, nic sie nie zmienilo
  bool take(BagItem i);                 // zwolnione miejsce od razu zajmuje czekajaca nagroda
  uint8_t waiting(BagItem i) const { return i < BAG_COUNT ? owed[i] : 0; }  // nagrody ligi i rajdu bez miejsca w plecaku
  bool use(BagItem i);                  // przysmak i kamien na aktywnym stworku

  // --- seria ---
  const Chain &chain() const { return row; }
  void met(int16_t species);            // wygrana albo zlapanie; zwykla przerwa nie zeruje serii
  uint16_t shinyBonus() const;          // dodatek do Pet::stepShinyChancePer4096()
  uint16_t shinyChance() const { return pet.stepShinyChancePer4096() + shinyBonus(); }

  // --- zdarzenia gry ---
  void caught(int16_t species, bool isNew, bool shiny);
  BagItem battleLoot(uint8_t roll);     // BAG_COUNT = nic
  void leagueResult(uint8_t challenge, bool won, bool &firstWin);
  bool raidWon(uint32_t id, int16_t boss);           // false = ta nagroda juz byla
  bool giftReceived(uint32_t id, BagItem item);
  bool giftAvailable(uint32_t day) const { return !day || day != giftDay; }
  void giftSent(uint32_t day);
  void note(AlbumKind kind, int16_t species);

  // --- album i cele ---
  uint8_t albumCount() const;
  const AlbumEvent &albumAt(uint8_t i) const { return album[i < ALBUM_SIZE ? i : 0]; }  // 0 = najnowsze
  const WorldStats &stats() const { return world; }
  uint32_t goalProgress(Goal g) const;
  static uint32_t goalTarget(Goal g);
  bool goalDone(Goal g) const { return world.goals & (1 << g); }
  static uint8_t goalCompanion(Goal g);  // COMP_NONE = nagroda to kamien ewolucji
  bool companionUnlocked(uint8_t id) const;
  Goal nextGoal() const;                 // najblizszy osiagalny, GOAL_COUNT = wszystkie zdobyte
  Goal checkGoals();                     // rozdaje najwyzej jedna nagrode, GOAL_COUNT = nic nowego

  bool flushDue() const { return unsavedSteps >= 100; }  // kazdy krok osobno zuzywalby flash
  void flush();                          // kroki jajka: razem z zapisem okresowym gry

 private:
  Preferences &nvs;
  Pet &pet;
  uint8_t travel = 0;
  IncubatorEgg egg = {};
  uint8_t bag[BAG_COUNT] = {};
  uint8_t owed[BAG_COUNT] = {};
  Chain row = {};
  AlbumEvent album[ALBUM_SIZE] = {};
  WorldStats world = {};
  uint32_t giftDay = 0, rewardId = 0;
  uint16_t unsavedSteps = 0;

  bool saveEgg();
  bool saveBag();
  void reward(BagItem i);
  void payOwed();
  bool saveWorld();
  bool firstReward(uint32_t id);
};
