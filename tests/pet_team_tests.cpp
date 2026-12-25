#include <cstring>
#include <iostream>

#include "pet.h"
#include "pet_team.h"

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

struct PetTestAccess {
  static Preferences &prefs(Pet &p) { return p.prefs; }
  static void save(Pet &p) { p.save(); }
  static uint8_t bondToday(Pet &p) { return p.bondToday; }
  static void setBondToday(Pet &p, uint8_t v) { p.bondToday = v; }
};

static const uint32_t UID_A = 0x1111AAAAu;
static const uint32_t UID_P = 0x2222BBBBu;

// Aktywny stworek (Charmander) z zapisem w stubie NVS.
static void makeActive(Pet &p) {
  p.begin();  // zaklada zapis (jajko) w stubie
  p.chooseStarter(4);
  p.eggTap(); p.eggTap(); p.eggTap();
  p.uid = UID_A;
  p.ageMinutes = 5 * MINUTES_PER_LEVEL;
  p.bond = 33;
  p.shiny = false;  // stub random() = 0 robi z kazdego jajka shiny
  strcpy(p.nick, "Ognik");
  PetTestAccess::save(p);
}

static PetSlot pickedSlot() {
  PetSlot s = makeFreshSlot(7, true, true, UID_P, 3, 4, 5);  // Squirtle, shiny, zlapany
  s.ageMinutes = 0;
  return s;
}

// "Restart": nowy Pet na kopii NVS
static void reboot(Pet &out, Preferences from) {
  PetTestAccess::prefs(out) = from;
  PetTestAccess::prefs(out).crashAfter = -1;
  out.begin();
}

static void testSnapshotRestoreRoundTrip() {
  Pet src;
  makeActive(src);
  src.fullness = 61; src.joy = 52; src.energy = 43; src.hygiene = 34; src.poops = 2; src.weight = 17;
  src.trAtk = 9; src.trDef = 8; src.trSpe = 7; src.careMistakes = 3; src.medals = 5; src.berryKnown = true;
  PetSlot s = src.snapshot();
  EXPECT_EQ(s.speciesId, 4);
  EXPECT_EQ(s.uid, UID_A);

  Pet dst;
  dst.begin();
  EXPECT_TRUE(dst.restore(s));
  EXPECT_EQ(dst.speciesId, 4);
  EXPECT_EQ(dst.uid, UID_A);
  EXPECT_EQ(dst.ageMinutes, src.ageMinutes);
  EXPECT_EQ(dst.fullness, 61); EXPECT_EQ(dst.joy, 52); EXPECT_EQ(dst.energy, 43); EXPECT_EQ(dst.hygiene, 34);
  EXPECT_EQ(dst.poops, 2); EXPECT_EQ(dst.weight, 17);
  EXPECT_EQ(dst.geneAtk, src.geneAtk); EXPECT_EQ(dst.geneDef, src.geneDef); EXPECT_EQ(dst.geneSpe, src.geneSpe);
  EXPECT_EQ(dst.trAtk, 9); EXPECT_EQ(dst.trDef, 8); EXPECT_EQ(dst.trSpe, 7);
  EXPECT_EQ(dst.careMistakes, 3); EXPECT_EQ(dst.bond, 33); EXPECT_EQ(dst.medals, 5);
  EXPECT_TRUE(dst.berryKnown);
  EXPECT_TRUE(!dst.hat);
  EXPECT_TRUE(strcmp(dst.nick, "Ognik") == 0);

  PetSlot again = dst.snapshot();
  EXPECT_TRUE(memcmp(&s, &again, sizeof(s)) == 0);  // nic nie zgubione ani dolozone
}

static void testHatTravelsWithSlot() {
  Pet src;
  makeActive(src);
  src.hat = true;
  PetSlot s = src.snapshot();
  EXPECT_TRUE(s.flags & SLOT_FLAG_HAT);
  EXPECT_EQ(s.version, PET_SLOT_VERSION);  // bez bumpa wersji: stare zapisy zostaja wazne
  Pet dst;
  dst.begin();
  EXPECT_TRUE(dst.restore(s));
  EXPECT_TRUE(dst.hat);
  s.flags &= ~SLOT_FLAG_HAT;
  EXPECT_TRUE(dst.restore(s));
  EXPECT_TRUE(!dst.hat);
}

static void testRestoreRejectsInvalidSlot() {
  Pet p;
  makeActive(p);
  PetSlot empty = {};
  EXPECT_TRUE(!p.restore(empty));
  EXPECT_EQ(p.speciesId, 4);
  PetSlot bad = pickedSlot();
  bad.speciesId = PET_COUNT + 1;
  EXPECT_TRUE(!p.restore(bad));
  EXPECT_EQ(p.speciesId, 4);
}

static void testEggCannotBeSnapshotOrSwapped() {
  Pet p;
  p.begin();  // jajko
  EXPECT_TRUE(p.isEgg());
  PetSlot s = p.snapshot();
  EXPECT_TRUE(petSlotEmpty(s));
  PetTeam team(p);
  team.begin();
  EXPECT_TRUE(team.put(0, pickedSlot()));
  EXPECT_EQ(team.swapBlock(0, false), SWAP_EGG);
  EXPECT_TRUE(!team.swapWith(0));
}

static void testSwapHappyPath() {
  Pet p;
  makeActive(p);
  PetTeam team(p);
  team.begin();
  EXPECT_EQ(team.count(), 0);
  EXPECT_EQ(team.firstFree(), 0);
  EXPECT_TRUE(team.put(0, pickedSlot()));
  EXPECT_TRUE(!team.put(0, pickedSlot()));  // slot zajety
  EXPECT_EQ(team.swapBlock(1, false), SWAP_EMPTY_SLOT);
  EXPECT_TRUE(!team.swapWith(1));

  p.energy = 9;
  EXPECT_TRUE(team.swapWith(0));
  EXPECT_EQ(p.energy, 9);  // one bar for the whole team
  EXPECT_EQ(p.speciesId, 7);
  EXPECT_EQ(p.uid, UID_P);
  EXPECT_TRUE(p.caughtOrigin);
  EXPECT_TRUE(p.shiny);
  EXPECT_EQ(team.slot(0).speciesId, 4);
  EXPECT_EQ(team.slot(0).uid, UID_A);
  EXPECT_TRUE(strcmp(team.slot(0).nick, "Ognik") == 0);
  EXPECT_TRUE(!team.journalPending());
  EXPECT_EQ(team.count(), 1);
}

static void testSwapBlocks() {
  Pet p;
  makeActive(p);
  PetTeam team(p);
  team.begin();
  team.put(0, pickedSlot());
  EXPECT_EQ(team.swapBlock(0, false), SWAP_OK);
  EXPECT_EQ(team.swapBlock(0, true), SWAP_BUSY);
  p.sleeping = true;
  EXPECT_EQ(team.swapBlock(0, false), SWAP_SLEEPING);
  p.sleeping = false;
  p.expeditionEndEpoch = 12345;
  EXPECT_EQ(team.swapBlock(0, false), SWAP_EXPEDITION);
  p.expeditionEndEpoch = 0;
  p.ceremony = CER_FAREWELL;
  EXPECT_EQ(team.swapBlock(0, false), SWAP_CEREMONY);
  p.ceremony = CER_NONE;
  EXPECT_EQ(team.swapBlock(0, false), SWAP_OK);
}

static void clearDex(Pet &p, int16_t dex) {
  p.dexReg[(dex - 1) >> 3] &= (uint8_t)~(1 << ((dex - 1) & 7));
  p.dexShinyReg[(dex - 1) >> 3] &= (uint8_t)~(1 << ((dex - 1) & 7));
}
static void setDex(Pet &p, int16_t dex, bool shiny) {
  p.dexReg[(dex - 1) >> 3] |= (uint8_t)(1 << ((dex - 1) & 7));
  if (shiny) p.dexShinyReg[(dex - 1) >> 3] |= (uint8_t)(1 << ((dex - 1) & 7));
}

// Klucz: zanik zasilania po kazdym zapisie wymiany. Po restarcie dokladnie dwa stworki
// (A i P), kazdy raz, jeden aktywny, drugi w slocie, pola aktywnego pasuja do jego uid,
// a dex nie dostaje wpisu "wyhodowany" dla stworka zlapanego (takze przy stanie posrednim).
// activeCaught=false: A wyhodowany (gatunek 4 w dexie), P zlapany (gatunek 7 poza dexem).
// activeCaught=true: A zlapany (4 poza dexem), P wyhodowany shiny (7 w dexie).
static void runPowerLossLoop(bool activeCaught) {
  bool completed = false;
  int tested = 0;
  for (int n = 0; n < 1000 && !completed; n++) {
    Pet p;
    makeActive(p);
    PetSlot pick = makeFreshSlot(7, true, !activeCaught, UID_P, 3, 4, 5);
    if (activeCaught) {
      p.caughtOrigin = true;
      clearDex(p, 4);
      setDex(p, 7, true);
    }
    PetTestAccess::save(p);
    PetTeam team(p);
    team.begin();
    team.put(2, pick);
    PetTestAccess::prefs(p).crashAfter = n;
    bool crashed = false;
    try {
      team.swapWith(2);
    } catch (const PowerLoss &) {
      crashed = true;
    }
    completed = !crashed;
    tested++;

    Pet q;
    reboot(q, PetTestAccess::prefs(p));
    PetTeam teamQ(q);
    teamQ.begin();

    bool activeIsA = q.uid == UID_A;
    bool activeIsP = q.uid == UID_P;
    EXPECT_TRUE(activeIsA || activeIsP);
    EXPECT_EQ(teamQ.count(), 1);  // ani strata, ani duplikat w druzynie
    uint32_t slotUid = teamQ.slot(2).uid;
    EXPECT_TRUE(activeIsA ? slotUid == UID_P : slotUid == UID_A);
    EXPECT_TRUE(!teamQ.journalPending());
    // pola aktywnego pasuja do jego uid (nie mieszanka A i P)
    EXPECT_EQ(q.speciesId, activeIsA ? 4 : 7);
    EXPECT_EQ(q.bond, activeIsA ? 33 : 0);
    EXPECT_EQ(q.shiny, activeIsP);
    EXPECT_EQ(q.caughtOrigin, activeIsA ? activeCaught : !activeCaught);
    EXPECT_EQ(teamQ.slot(2).speciesId, activeIsA ? 7 : 4);
    // dex: zlapany nigdy nie wpisany jako wyhodowany, wyhodowany zostaje wpisany
    int16_t caughtDex = activeCaught ? 4 : 7;
    int16_t bredDex = activeCaught ? 7 : 4;
    EXPECT_TRUE(!q.isRegistered(caughtDex));
    EXPECT_TRUE(!q.isShinyRegistered(caughtDex));
    EXPECT_TRUE(q.isRegistered(bredDex));
    if (completed) {
      EXPECT_TRUE(activeIsP);  // bez zaniku wymiana sie konczy
    }
  }
  EXPECT_TRUE(completed);
  std::cout << "wymiana (" << (activeCaught ? "A zlapany" : "A wyhodowany") << "): " << tested
            << " punktow zaniku zasilania sprawdzonych\n";
  EXPECT_TRUE(tested > 80);  // Pet::save() to prawie 90 zapisow: kazdy punkt pokryty
}

static void testSwapSurvivesPowerLossAtEveryWrite() {
  runPowerLossLoop(false);
  runPowerLossLoop(true);
}

static void testFullNvsLeavesEverythingUntouched() {
  Pet p;
  makeActive(p);
  PetTeam team(p);
  team.begin();
  team.put(0, pickedSlot());
  PetTestAccess::prefs(p).failWrites = true;  // putBytes zwraca 0
  EXPECT_TRUE(!team.swapWith(0));
  PetTestAccess::prefs(p).failWrites = false;
  EXPECT_EQ(p.uid, UID_A);
  EXPECT_EQ(p.speciesId, 4);
  EXPECT_EQ(team.slot(0).uid, UID_P);
  EXPECT_TRUE(!team.journalPending());
  EXPECT_TRUE(team.swapWith(0));  // po zwolnieniu miejsca dziala
  EXPECT_EQ(p.uid, UID_P);
}

static void testUnknownJournalStateResolvesWithoutLoss() {
  Pet p;
  makeActive(p);
  PetTeam team(p);
  team.begin();
  team.put(0, pickedSlot());
  PetTestAccess::prefs(p).crashAfter = 1;  // dziennik zapisany, nic wiecej
  try { team.swapWith(0); } catch (const PowerLoss &) {}
  Pet q;
  reboot(q, PetTestAccess::prefs(p));
  // aktywny zmienia sie na stworka spoza dziennika (np. import backupu z nowym uid)
  q.uid = 0x7777CCCCu;
  PetTestAccess::save(q);
  Pet r;
  reboot(r, PetTestAccess::prefs(q));
  PetTeam teamR(r);
  teamR.begin();
  EXPECT_TRUE(!teamR.journalPending());
  EXPECT_EQ(r.uid, 0x7777CCCCu);        // aktywny zostaje
  EXPECT_TRUE(teamR.hasUid(UID_A));     // A i P w druzynie, nic nie zginelo
  EXPECT_TRUE(teamR.hasUid(UID_P));
  EXPECT_EQ(teamR.count(), 2);
}

static void testForeignJournalVersionIsKeptAndBlocks() {
  Pet p;
  makeActive(p);
  PetTeam team(p);
  team.begin();
  team.put(0, pickedSlot());
  uint8_t junk[5] = { 9, 9, 9, 9, 9 };
  PetTestAccess::prefs(p).putBytes("teamsw", junk, sizeof(junk));
  Pet q;
  reboot(q, PetTestAccess::prefs(p));
  PetTeam teamQ(q);
  teamQ.begin();
  EXPECT_TRUE(teamQ.journalPending());  // nie kasujemy czegos, czego nie rozumiemy
  EXPECT_EQ(teamQ.swapBlock(0, false), SWAP_JOURNAL);
  EXPECT_TRUE(!teamQ.swapWith(0));
}

static void testDuplicateUidIsRejected() {
  Pet p;
  makeActive(p);
  PetTeam team(p);
  team.begin();
  PetSlot same = pickedSlot();
  same.uid = UID_A;  // ten sam osobnik co aktywny
  EXPECT_TRUE(!team.put(0, same));
  EXPECT_TRUE(team.put(0, pickedSlot()));
  EXPECT_TRUE(!team.put(1, pickedSlot()));  // ten sam uid juz w druzynie
}

static void testNewEggClearsIdentity() {
  Pet p;
  makeActive(p);
  p.caughtOrigin = true;
  p.newEgg();
  EXPECT_TRUE(p.isEgg());
  EXPECT_EQ(p.uid, 0u);
  EXPECT_TRUE(!p.caughtOrigin);
}

static void testRestoreKeepsPlayerDailyLimits() {
  Pet p;
  makeActive(p);
  PetTeam team(p);
  team.begin();
  team.put(0, pickedSlot());
  PetTestAccess::setBondToday(p, 6);  // dzienny limit wiezi jest limitem gracza
  uint8_t before = PetTestAccess::bondToday(p);
  EXPECT_TRUE(before > 0);
  EXPECT_TRUE(team.swapWith(0));
  EXPECT_EQ(PetTestAccess::bondToday(p), before);  // wymiana nie zeruje limitu
}

static void testSwapAfterRecoveryStillWorks() {
  Pet p;
  makeActive(p);
  PetTeam team(p);
  team.begin();
  team.put(0, pickedSlot());
  PetTestAccess::prefs(p).crashAfter = 40;  // w srodku Pet::save() po zapisaniu dziennika
  try { team.swapWith(0); } catch (const PowerLoss &) {}
  Pet q;
  reboot(q, PetTestAccess::prefs(p));
  PetTeam teamQ(q);
  teamQ.begin();
  EXPECT_EQ(q.uid, UID_P);
  EXPECT_TRUE(teamQ.swapWith(0));  // z powrotem na A
  EXPECT_EQ(q.uid, UID_A);
  EXPECT_EQ(q.speciesId, 4);
}

static void testCaughtOriginIsNotRegisteredAsBred() {
  Pet p;
  makeActive(p);
  EXPECT_TRUE(p.isRegistered(4));
  EXPECT_TRUE(!p.isRegistered(7));
  PetTeam team(p);
  team.begin();
  team.put(0, pickedSlot());
  EXPECT_TRUE(team.swapWith(0));
  EXPECT_TRUE(!p.isRegistered(7));  // restore() nie rejestruje zlapanego
  Pet q;
  reboot(q, PetTestAccess::prefs(p));
  EXPECT_EQ(q.speciesId, 7);
  EXPECT_TRUE(!q.isRegistered(7));  // load() tez nie
}

static void testLegacySaveGetsUidLazily() {
  Pet p;
  makeActive(p);
  PetTestAccess::prefs(p).remove("uid");
  PetTestAccess::prefs(p).remove("orig");
  Pet q;
  reboot(q, PetTestAccess::prefs(p));
  EXPECT_TRUE(q.uid != 0);
  EXPECT_EQ(PetTestAccess::prefs(q).getUInt("uid", 0), q.uid);  // zapisany od razu
  EXPECT_TRUE(!q.caughtOrigin);
}

static void testCorruptSlotIsIgnoredNotFatal() {
  Pet p;
  makeActive(p);
  PetTeam team(p);
  team.begin();
  team.put(1, pickedSlot());
  uint8_t junk[7] = { 1, 2, 3, 4, 5, 6, 7 };
  PetTestAccess::prefs(p).putBytes("team1", junk, sizeof(junk));
  Pet q;
  reboot(q, PetTestAccess::prefs(p));
  PetTeam teamQ(q);
  teamQ.begin();
  EXPECT_EQ(teamQ.count(), 0);
  EXPECT_EQ(q.speciesId, 4);
}

static void testReleaseFreesSlot() {
  Pet p;
  makeActive(p);
  PetTeam team(p);
  team.begin();
  team.put(3, pickedSlot());
  EXPECT_EQ(team.firstFree(), 0);
  EXPECT_TRUE(team.hasUid(UID_P));
  EXPECT_TRUE(team.release(3));
  EXPECT_TRUE(!team.hasUid(UID_P));
  EXPECT_TRUE(!team.release(3));  // juz pusty
  Pet q;
  reboot(q, PetTestAccess::prefs(p));
  PetTeam teamQ(q);
  teamQ.begin();
  EXPECT_EQ(teamQ.count(), 0);
}

static void testImportBackupGivesNewUid() {
  Pet p;
  makeActive(p);
  uint8_t buf[Pet::BACKUP_MAX_BYTES];
  size_t n = p.exportBackup(buf, sizeof(buf));
  EXPECT_TRUE(n > 0);
  uint32_t before = p.uid;
  EXPECT_TRUE(p.importBackup(buf, n));
  EXPECT_TRUE(p.uid != 0);
  EXPECT_TRUE(p.uid != before);  // klon dozwolony z zalozenia, ale z nowym uid
  EXPECT_TRUE(!p.caughtOrigin);
}

static void testWardrobePersistence() {
  Pet p;
  makeActive(p);
  auto &prefs=PetTestAccess::prefs(p);
  prefs.putBool("hat",true);
  p.begin();
  EXPECT_EQ(p.hat,HAT_WOVEN);
  prefs.putBool("hat",false);
  p.begin();
  EXPECT_EQ(p.hat,HAT_NONE);
  for (uint8_t id=0;id<HAT_COUNT;++id) {
    p.setHat(id);
    Pet other;
    reboot(other,prefs);
    EXPECT_EQ(other.hat,id);
    PetTeam team(other);
    team.begin();
    EXPECT_TRUE(team.put(0,pickedSlot()));
    EXPECT_TRUE(team.swapWith(0));
    EXPECT_EQ(other.hat,HAT_NONE);
    EXPECT_TRUE(other.shiny && other.caughtOrigin);
    other.setHat(HAT_FROG);
    EXPECT_TRUE(team.swapWith(0));
    EXPECT_EQ(other.hat,id);
    EXPECT_EQ(other.uid,UID_A);
    EXPECT_TRUE(!other.shiny && !other.caughtOrigin);
    EXPECT_TRUE(team.swapWith(0));
    EXPECT_EQ(other.hat,HAT_FROG);
  }
  prefs.putUChar("hat",255);
  p.begin();
  EXPECT_EQ(p.hat,HAT_NONE);
  p.setHat(HAT_COUNT);
  EXPECT_EQ(p.hat,HAT_NONE);
}

#include "trade.h"
#include <deque>
struct Wire: PvpLink {
  Wire *other=nullptr;
  std::deque<PvpInPacket> q;
  bool on=false,drop=false;
  bool start(uint8_t *) override { return on=true; }
  void stop() override { on=false; q.clear(); }
  bool running() const override { return on; }
  bool send(const PvpOutPacket &p) override {
    PvpInPacket f;
    uint8_t mac[6]={1,2,3,4,5,6};
    if(!drop && other->on && pvpInPacketFrom(mac,p.data,p.len,f)) other->q.push_back(f);
    return true;
  }
  bool receive(PvpInPacket &f) override {
    if(q.empty()) return false;
    f=q.front(); q.pop_front(); return true;
  }
};

static void tradeTests() {
  for(int mode=0;mode<7;++mode) {
    Pet a,b; makeActive(a); makeActive(b);
    PetTeam ta(a),tb(b);
    auto s=pickedSlot();
    EXPECT_TRUE(ta.put(1,s));
    s.speciesId=DEX_COUNT;
    if(mode!=3) s.uid++;
    EXPECT_TRUE(tb.put(2,s));
    Wire x,y; x.other=&y; y.other=&x;
    Trade left(ta,x),right(tb,y);
    b.sleeping=true;
    EXPECT_EQ(tb.swapBlock(2,false),SWAP_SLEEPING);
    EXPECT_TRUE(!tb.swapWith(2));
    EXPECT_TRUE(!right.begin(0,456,0));
    EXPECT_TRUE(!left.begin(0,123,0));
    EXPECT_TRUE(ta.setFavorite(1,true));
    EXPECT_TRUE(!left.begin(1,123,0));  // ulubiony nie trafia na wymiane
    EXPECT_TRUE(!left.pending() && !left.active());
    EXPECT_TRUE(ta.setFavorite(1,false));
    EXPECT_TRUE(left.begin(1,123,0));
    EXPECT_TRUE(right.begin(2,456,0));
    uint32_t t=0;
    auto run=[&](int n) {
      while(n-->0) { left.tick(t); right.tick(t); t+=210; }
    };
    run(6);
    EXPECT_EQ(left.code(),right.code());
    left.confirm(); run(3);
    EXPECT_EQ(ta.slot(1).uid,UID_P);
    EXPECT_TRUE(!left.pending());
    if(mode==1) {right.close();run(2);EXPECT_EQ(left.state(),Trade::Cancel);continue;}
    if(mode==2) PetTestAccess::prefs(b).failWrites=true;
    right.confirm();
    if(mode==6) {
      // Peer commits while the final acknowledgement is lost. After
      // restart replay the journal, never send a second creature.
      left.tick(t);
      right.tick(t);
      x.drop=true;
      left.tick(t);
      EXPECT_EQ(left.state(),Trade::Done);
      EXPECT_EQ(ta.slot(1).uid,s.uid);
      left.close();
      Pet fresh; reboot(fresh,PetTestAccess::prefs(a));
      PetTeam resumed(fresh); resumed.begin();
      Trade retry(resumed,x);
      x.drop=false;
      EXPECT_TRUE(retry.begin(0,999,t));
      for(int i=0;i<15;++i,t+=210) { retry.tick(t); right.tick(t); }
      EXPECT_EQ(retry.state(),Trade::Success);
      EXPECT_EQ(right.state(),Trade::Success);
      EXPECT_EQ(resumed.slot(1).uid,s.uid);
      EXPECT_EQ(tb.slot(2).uid,UID_P);
      EXPECT_EQ(resumed.count(),1);
      continue;
    }
    if(mode==4 || mode==5) y.drop=true;
    run(6);
    if(mode==2 || mode==3) {
      EXPECT_EQ(ta.slot(1).uid,UID_P);
      EXPECT_EQ(tb.slot(2).uid,s.uid);
      EXPECT_TRUE(!right.pending());
      continue;
    }
    if(mode==4 || mode==5) {
      EXPECT_TRUE(right.pending());
      EXPECT_TRUE(!tb.release(2));
      right.close(); y.drop=false;
      Pet fresh; reboot(fresh,PetTestAccess::prefs(b));
      PetTeam resumed(fresh); resumed.begin();
      Trade retry(resumed,y);
      EXPECT_TRUE(retry.begin(0,789,t));
      if(mode==5) {left.close(); EXPECT_TRUE(left.begin(1,654,t));}
      for(int i=0;i<15;++i,t+=210) {left.tick(t);retry.tick(t);}
      EXPECT_TRUE(!retry.pending());
      EXPECT_EQ(resumed.slot(2).uid,mode==4?UID_P:s.uid);
      continue;
    }
    EXPECT_EQ(left.state(),Trade::Success);
    EXPECT_EQ(right.state(),Trade::Success);
    EXPECT_TRUE(b.sleeping);
    EXPECT_EQ(ta.slot(1).uid,s.uid);
    EXPECT_EQ(tb.slot(2).uid,UID_P);
    EXPECT_TRUE(a.isCaught(DEX_COUNT));
    EXPECT_TRUE(!left.pending() && !right.pending());
    EXPECT_TRUE(a.uid==UID_A);
    EXPECT_EQ(b.uid,UID_A);
  }
}

// East Blue changes hands like any other creature and lands in its own Pokedex marks.
static void tradeEastBlue() {
  for(int id : {EAST_FIRST, PET_COUNT}) {
    Pet a,b; makeActive(a); makeActive(b);
    PetTeam ta(a),tb(b);
    auto s=pickedSlot();
    EXPECT_TRUE(ta.put(1,s));
    const int16_t given=s.speciesId;
    s.speciesId=(int16_t)id; s.uid++; s.flags|=SLOT_FLAG_SHINY;
    EXPECT_TRUE(tb.put(2,s));
    const int known=a.caughtCount();
    uint8_t maps[3*DEX_BITMAP_BYTES];
    memcpy(maps,a.dexReg,sizeof a.dexReg);
    memcpy(maps+DEX_BITMAP_BYTES,a.dexShinyReg,sizeof a.dexShinyReg);
    memcpy(maps+2*DEX_BITMAP_BYTES,a.dexCaught,sizeof a.dexCaught);
    Wire x,y; x.other=&y; y.other=&x;
    Trade left(ta,x),right(tb,y);
    uint32_t t=0;
    auto run=[&](int n) { while(n-->0) { left.tick(t); right.tick(t); t+=210; } };
    EXPECT_TRUE(left.begin(1,123,t));
    EXPECT_TRUE(right.begin(2,456,t));
    run(6); left.confirm(); right.confirm(); run(9);
    EXPECT_EQ(left.state(),Trade::Success);
    EXPECT_EQ(right.state(),Trade::Success);
    EXPECT_EQ(ta.slot(1).speciesId,id);
    EXPECT_EQ(tb.slot(2).speciesId,given);
    const int after=a.caughtCount();
    EXPECT_EQ(after,known+1);
    EXPECT_TRUE(a.isCaught((int16_t)id) && a.isShinyRegistered((int16_t)id));
    // the Pokemon bitmaps are full: nothing may spill into them
    EXPECT_TRUE(!memcmp(maps,a.dexReg,sizeof a.dexReg));
    EXPECT_TRUE(!memcmp(maps+DEX_BITMAP_BYTES,a.dexShinyReg,sizeof a.dexShinyReg));
    EXPECT_TRUE(!memcmp(maps+2*DEX_BITMAP_BYTES,a.dexCaught,sizeof a.dexCaught));
    Pet again; PetTestAccess::prefs(again)=PetTestAccess::prefs(a); again.begin();
    EXPECT_TRUE(again.isCaught((int16_t)id));
    EXPECT_TRUE(b.isCaught(given));
  }
}

static void tradeTimeStartsWithPartner() {
  Pet a,b; makeActive(a); makeActive(b);
  PetTeam ta(a),tb(b);
  auto s=pickedSlot();
  EXPECT_TRUE(ta.put(1,s));
  s.uid++;
  EXPECT_TRUE(tb.put(1,s));
  Wire x,y; x.other=&y; y.other=&x;
  Trade left(ta,x),right(tb,y);
  uint32_t t=0;
  EXPECT_TRUE(left.begin(1,123,t));
  for(;t<40000;t+=210) left.tick(t);
  EXPECT_TRUE(right.begin(1,456,t));  // the partner opens the screen 40 s later
  for(const uint32_t end=t+30000;t<end;t+=210) { left.tick(t); right.tick(t); }
  EXPECT_EQ(left.state(),Trade::Offer);
  EXPECT_EQ(right.state(),Trade::Offer);
  for(const uint32_t end=t+20000;t<end;t+=210) { left.tick(t); right.tick(t); }
  EXPECT_EQ(left.state(),Trade::Cancel);  // nobody confirmed

  left.close();
  Trade alone(ta,x);
  EXPECT_TRUE(alone.begin(1,789,t));
  for(const uint32_t end=t+46000;t<end;t+=210) alone.tick(t);
  EXPECT_EQ(alone.state(),Trade::Cancel);
}

// The partner never voted, or is gone: the team must not stay locked.
static void tradeAlone() {
  Pet a,b; makeActive(a); makeActive(b);
  PetTeam ta(a),tb(b);
  auto s=pickedSlot();
  EXPECT_TRUE(ta.put(1,s));
  s.uid++;
  EXPECT_TRUE(tb.put(2,s));
  Wire x,y; x.other=&y; y.other=&x;
  Trade left(ta,x),right(tb,y);
  uint32_t t=0;
  auto run=[&](int n) { while(n-->0) { left.tick(t); right.tick(t); t+=210; } };
  EXPECT_TRUE(left.begin(1,123,t));
  EXPECT_TRUE(right.begin(2,456,t));
  run(6); left.confirm(); run(3);
  EXPECT_TRUE(!left.stuck() && !left.abandon());
  y.drop=true;
  right.confirm(); run(3);
  EXPECT_EQ(right.state(),Trade::Vote);
  EXPECT_TRUE(right.pending() && !tb.release(2));
  EXPECT_TRUE(!right.abandon());  // not before the partner had time to answer
  left.close(); right.close();
  Pet fresh; reboot(fresh,PetTestAccess::prefs(b));
  PetTeam resumed(fresh); resumed.begin();
  Trade retry(resumed,y);
  EXPECT_TRUE(retry.begin(0,789,t));
  for(const uint32_t end=t+46000;t<end;t+=210) retry.tick(t);
  EXPECT_EQ(retry.state(),Trade::Error);
  EXPECT_TRUE(retry.stuck() && retry.abandon());
  EXPECT_TRUE(!retry.pending() && !retry.active());
  EXPECT_EQ(resumed.slot(2).uid,s.uid);
  EXPECT_TRUE(resumed.setFavorite(2,true));

  // A damaged journal cannot be finished by anybody
  PetTestAccess::prefs(a).putBytes("trade","junk",4);
  EXPECT_TRUE(!left.begin(1,5,t));
  EXPECT_TRUE(!left.pending());
  EXPECT_EQ(ta.slot(1).uid,UID_P);
  EXPECT_TRUE(left.begin(1,5,t));
}

static void eastCare() {
  for (int id=EAST_FIRST;id<EAST_FIRST+7;++id) {
    Pet p;
    p.begin();
    EXPECT_TRUE(!p.chooseEastStarter(EAST_FIRST+7));
    EXPECT_TRUE(p.chooseEastStarter(id));
    EXPECT_TRUE(!p.isEgg() && !p.awaitingStarter() && p.uid);
    EXPECT_TRUE(p.isRegistered(id));
    EXPECT_TRUE(!p.chooseEastStarter(EAST_FIRST));
    p.fullness=25; p.hygiene=30;
    p.feed(); p.clean(); p.caress();
    EXPECT_TRUE(p.fullness>25 && p.hygiene==100 && p.bond>0);
    p.toggleLight(); EXPECT_TRUE(p.sleeping); p.toggleLight();
    p.persist();
    Pet saved;
    reboot(saved,PetTestAccess::prefs(p));
    EXPECT_EQ(saved.speciesId,id);
    EXPECT_EQ(saved.uid,p.uid);
    EXPECT_EQ(saved.fullness,p.fullness);
    EXPECT_EQ(saved.bond,p.bond);
    EXPECT_TRUE(!saved.awaitingStarter() && saved.atkStat() && saved.defStat() && saved.speStat());
    PetTeam team(saved); team.begin();
    EXPECT_TRUE(team.put(0,pickedSlot()) && team.swapWith(0));
    EXPECT_EQ(team.slot(0).speciesId,id);
    EXPECT_TRUE(team.swapWith(0));
    EXPECT_EQ(saved.speciesId,id);
    if (id!=EAST_FIRST+6) continue;
    for (int level:{5,12,20}) {
      saved.fullness=saved.joy=saved.energy=saved.hygiene=100;
      saved.ageMinutes=(level-2)*MINUTES_PER_LEVEL;
      EXPECT_TRUE(!saved.canEvolveNow());
      saved.ageMinutes+=MINUTES_PER_LEVEL;
      EXPECT_TRUE(saved.canEvolveNow());
      const int next=saved.speciesId+1;
      saved.evolveTo(next);
      EXPECT_EQ(saved.speciesId,next);
      EXPECT_EQ(saved.uid,p.uid);
      gMockMillis+=EVOLVE_ANIM_MS+1;
      Pet again;
      reboot(again,PetTestAccess::prefs(saved));
      EXPECT_EQ(again.speciesId,next);
    }
    EXPECT_TRUE(!saved.canEvolveNow());
  }
}
int main() {
  eastCare();
  tradeTests();
  tradeEastBlue();
  tradeTimeStartsWithPartner();
  tradeAlone();
  testWardrobePersistence();
  testSnapshotRestoreRoundTrip();
  testHatTravelsWithSlot();
  testRestoreRejectsInvalidSlot();
  testEggCannotBeSnapshotOrSwapped();
  testSwapHappyPath();
  testSwapBlocks();
  testSwapSurvivesPowerLossAtEveryWrite();
  testSwapAfterRecoveryStillWorks();
  testFullNvsLeavesEverythingUntouched();
  testUnknownJournalStateResolvesWithoutLoss();
  testForeignJournalVersionIsKeptAndBlocks();
  testDuplicateUidIsRejected();
  testNewEggClearsIdentity();
  testRestoreKeepsPlayerDailyLimits();
  testCaughtOriginIsNotRegisteredAsBred();
  testLegacySaveGetsUidLazily();
  testCorruptSlotIsIgnoredNotFatal();
  testReleaseFreesSlot();
  testImportBackupGivesNewUid();
  if (failures) {
    std::cerr << failures << " pet_team test failure(s)\n";
    return 1;
  }
  std::cout << "pet_team tests OK\n";
  return 0;
}
