#include <cstring>
#include <iostream>

#include "FakeFlash.h"
#include "pet.h"
#include "pet_team.h"
#include "pokebox.h"
#include "pokebox_transfer.h"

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
};

using namespace pokebox_transfer;

static PetSlot mon(uint32_t uid, int16_t species = 7) {
  PetSlot s = makeFreshSlot(species, false, true, uid, 1, 2, 3);
  s.ageMinutes = uid;  // rozne rekordy
  snprintf(s.nick, sizeof(s.nick), "n%u", (unsigned)(uid % 1000));
  return s;
}

static bool sameSlot(const PetSlot &a, const PetSlot &b) { return memcmp(&a, &b, sizeof(PetSlot)) == 0; }

static void testBlankAndRoundTripFull() {
  FakeFlash fl(PBX_FLASH_BYTES);
  Preferences nv;
  Pokebox box(fl, nv);
  box.begin();
  EXPECT_EQ(box.state(), PBX_BLANK);
  EXPECT_TRUE(box.writable());
  EXPECT_EQ(box.count(), 0);
  for (uint32_t i = 1; i <= PBX_CAPACITY; i++) EXPECT_TRUE(box.add(mon(i)) >= 0);
  EXPECT_TRUE(box.full());
  EXPECT_EQ(box.add(mon(9999)), -1);  // pelny
  Pokebox again(fl, nv);
  again.begin();
  EXPECT_EQ(again.state(), PBX_OK);
  EXPECT_EQ(again.count(), PBX_CAPACITY);
  for (uint32_t i = 1; i <= PBX_CAPACITY; i++) EXPECT_TRUE(sameSlot(again.at((uint16_t)(i - 1)), mon(i)));
  EXPECT_EQ(fl.writeViolations, 0);
}

static void testDuplicateUidAndInvalidRejected() {
  FakeFlash fl(PBX_FLASH_BYTES);
  Preferences nv;
  Pokebox box(fl, nv);
  box.begin();
  EXPECT_TRUE(box.add(mon(5)) >= 0);
  EXPECT_EQ(box.add(mon(5)), -1);
  PetSlot bad = mon(6);
  bad.speciesId = 0;
  EXPECT_EQ(box.add(bad), -1);
  bad = mon(0);
  EXPECT_EQ(box.add(bad), -1);
  EXPECT_EQ(box.count(), 1);
}

// add() przerwany zanikiem zasilania na kazdej operacji flash: po restarcie stan = przed albo po
static void testAddSurvivesPowerLossAtEveryFlashOp() {
  for (int crash = 0; crash < 20; crash++) {
    for (size_t torn : {size_t(0), size_t(3), size_t(15), size_t(500)}) {
      FakeFlash fl(PBX_FLASH_BYTES);
  Preferences nv;
      {
        Pokebox seed(fl, nv);
        seed.begin();
        for (uint32_t i = 1; i <= 3; i++) seed.add(mon(i));
      }
      fl.tornBytes = torn;
      fl.crashAfter = crash;
      bool crashed = false;
      try {
        Pokebox box(fl, nv);
        box.begin();
        box.add(mon(77));
      } catch (const FlashPowerLoss &) {
        crashed = true;
      }
      fl.crashAfter = -1;
      Pokebox after(fl, nv);
      after.begin();
      EXPECT_EQ(after.state(), PBX_OK);
      bool hasNew = after.find(77) >= 0;
      EXPECT_EQ(after.count(), hasNew ? 4 : 3);
      for (uint32_t i = 1; i <= 3; i++) EXPECT_TRUE(after.find(i) >= 0);
      if (!crashed) EXPECT_TRUE(hasNew);
      // po awarii kolejny zapis dziala i nie psuje danych
      EXPECT_TRUE(after.add(mon(88)) >= 0);
      Pokebox final(fl, nv);
      final.begin();
      EXPECT_TRUE(final.find(88) >= 0);
      EXPECT_EQ(fl.writeViolations, 0);
      if (!crashed) break;
    }
  }
}

static void testCorruptedWinnerFallsBackToPrevious() {
  FakeFlash fl(PBX_FLASH_BYTES);
  Preferences nv;
  Pokebox box(fl, nv);
  box.begin();
  box.add(mon(1));  // seq 1 -> gen 0
  box.add(mon(2));  // seq 2 -> gen 1
  fl.mem[PBX_GEN_BYTES + PBX_HEADER_BYTES + 5] ^= 0x01;  // gen 1 uszkodzona
  Pokebox again(fl, nv);
  again.begin();
  EXPECT_EQ(again.state(), PBX_OK);
  EXPECT_EQ(again.count(), 1);
  EXPECT_TRUE(again.find(1) >= 0);
  EXPECT_TRUE(again.find(2) < 0);
  // kolejny zapis ma isc do uszkodzonej (nie zwycieskiej) generacji
  EXPECT_TRUE(again.add(mon(3)) >= 0);
  Pokebox third(fl, nv);
  third.begin();
  EXPECT_EQ(third.count(), 2);
  EXPECT_TRUE(third.find(1) >= 0 && third.find(3) >= 0);
}

static void testBothGenerationsCorruptBlocksWrites() {
  FakeFlash fl(PBX_FLASH_BYTES);
  Preferences nv;
  Pokebox box(fl, nv);
  box.begin();
  box.add(mon(1));
  box.add(mon(2));
  fl.mem[PBX_HEADER_BYTES + 5] ^= 0x01;
  fl.mem[PBX_GEN_BYTES + PBX_HEADER_BYTES + 5] ^= 0x01;
  std::vector<uint8_t> before = fl.mem;
  Pokebox again(fl, nv);
  again.begin();
  EXPECT_EQ(again.state(), PBX_CORRUPT);
  EXPECT_TRUE(!again.writable());
  EXPECT_EQ(again.add(mon(9)), -1);
  EXPECT_TRUE(!again.removeUid(1));
  EXPECT_TRUE(before == fl.mem);  // nic nie nadpisane
  EXPECT_TRUE(again.format());    // jawne czyszczenie (WIPE) dziala
  EXPECT_EQ(again.state(), PBX_BLANK);
  EXPECT_TRUE(again.add(mon(9)) >= 0);
}

static void testForeignAndNoPartition() {
  FakeFlash fl(PBX_FLASH_BYTES);
  Preferences nv;
  memset(fl.mem.data(), 0xEB, 64);  // jak naglowek FAT
  Pokebox box(fl, nv);
  box.begin();
  EXPECT_EQ(box.state(), PBX_BLANK);  // bez znacznika to stare dane, nie Pokebox gracza
  EXPECT_TRUE(box.add(mon(1)) >= 0);  // inicjalizuje obszar
  Pokebox again(fl, nv);
  again.begin();
  EXPECT_EQ(again.state(), PBX_OK);
  // ze znacznikiem (Pokebox byl zapisany) cudze dane to blokada
  FakeFlash alien(PBX_FLASH_BYTES);
  memset(alien.mem.data(), 0xEB, 64);
  nv.putBool("init", true);
  Pokebox locked(alien, nv);
  locked.begin();
  EXPECT_EQ(locked.state(), PBX_FOREIGN);
  EXPECT_EQ(locked.add(mon(1)), -1);
  FakeFlash none(PBX_FLASH_BYTES);
  none.hasPartition = false;
  Pokebox box2(none, nv);
  box2.begin();
  EXPECT_EQ(box2.state(), PBX_NOPART);
  EXPECT_EQ(box2.add(mon(1)), -1);
  EXPECT_TRUE(!box2.format());
  FakeFlash unreadable(PBX_FLASH_BYTES);
  unreadable.failRead = true;
  Pokebox box3(unreadable, nv);
  box3.begin();
  EXPECT_TRUE(!box3.writable());
}

static void testFlashErrorsRevertRam() {
  for (int which = 0; which < 2; which++) {
    FakeFlash fl(PBX_FLASH_BYTES);
  Preferences nv;
    Pokebox box(fl, nv);
    box.begin();
    box.add(mon(1));
    fl.failErase = which == 0;
    fl.failWrite = which == 1;
    EXPECT_EQ(box.add(mon(2)), -1);
    EXPECT_EQ(box.count(), 1);
    EXPECT_TRUE(box.find(2) < 0);
    EXPECT_TRUE(!box.removeUid(1));
    EXPECT_EQ(box.count(), 1);
    EXPECT_TRUE(box.find(1) >= 0);
    fl.failErase = fl.failWrite = false;
    EXPECT_TRUE(box.add(mon(2)) >= 0);  // odzyskuje sie po bledzie
    Pokebox again(fl, nv);
    again.begin();
    EXPECT_EQ(again.count(), 2);
  }
}

static void testSequenceWrapStillPicksNewest() {
  FakeFlash fl(PBX_FLASH_BYTES);
  Preferences nv;
  Pokebox box(fl, nv);
  box.begin();
  box.add(mon(1));  // gen 0, seq 1
  box.add(mon(2));  // gen 1, seq 2
  // ustawiamy seq: gen 0 = 0xFFFFFFFF, gen 1 = 0 (po zawinieciu nowsza), z poprawnym CRC
  auto setSeq = [&](int gen, uint32_t sq) {
    uint8_t *g = fl.mem.data() + gen * PBX_GEN_BYTES;
    memcpy(g + 8, &sq, 4);
    uint32_t crc = petSlotCrcUpdate(PET_SLOT_CRC_INIT, g, 12);
    crc = petSlotCrcUpdate(crc, g + PBX_HEADER_BYTES, PBX_CAPACITY * sizeof(PetSlot));
    memcpy(g + 12, &crc, 4);
  };
  setSeq(0, 0xFFFFFFFFu);
  setSeq(1, 0u);
  Pokebox again(fl, nv);
  again.begin();
  EXPECT_EQ(again.state(), PBX_OK);
  EXPECT_TRUE(again.find(2) >= 0);  // wygrala generacja z seq 0
  EXPECT_TRUE(again.add(mon(3)) >= 0);  // trafia do gen 0 z seq 1
  Pokebox third(fl, nv);
  third.begin();
  EXPECT_TRUE(third.find(3) >= 0 && third.find(2) >= 0);
}

static void testNewerGenerationBesideValidBlocksWrites() {
  FakeFlash fl(PBX_FLASH_BYTES);
  Preferences nv;
  Pokebox box(fl, nv);
  box.begin();
  box.add(mon(1));
  box.add(mon(2));
  fl.mem[PBX_GEN_BYTES + 4] = 9;  // gen 1 w formacie "v9"
  std::vector<uint8_t> before = fl.mem;
  Pokebox again(fl, nv);
  again.begin();
  EXPECT_EQ(again.state(), PBX_NEWER);
  EXPECT_EQ(again.add(mon(3)), -1);
  EXPECT_TRUE(before == fl.mem);
}

static void testReadErrorBlocksInsteadOfRollingBack() {
  FakeFlash fl(PBX_FLASH_BYTES);
  Preferences nv;
  Pokebox box(fl, nv);
  box.begin();
  box.add(mon(1));
  fl.failRead = true;
  Pokebox again(fl, nv);
  again.begin();
  EXPECT_TRUE(!again.writable());
}

// --- transfer z druzyna ---

struct World {
  Pet pet;
  PetTeam team;
  Preferences nv;
  Pokebox box;
  World(FakeFlash &fl) : team(pet), box(fl, nv) {}
  void boot() {
    pet.begin();
    team.begin();
    box.begin();
    reconcile(team, box);
  }
};

static const uint32_t UID_ACTIVE = 0xA0A0A0A0u;

static void makeActive(Pet &p) {
  p.begin();
  p.chooseStarter(4);
  p.eggTap(); p.eggTap(); p.eggTap();
  p.uid = UID_ACTIVE;
  p.shiny = false;
  PetTestAccess::save(p);
}

static void testStowAndTakeHappyPath() {
  FakeFlash fl(PBX_FLASH_BYTES);
  Preferences nv;
  World w(fl);
  makeActive(w.pet);
  w.team.begin();
  w.box.begin();
  EXPECT_TRUE(w.team.put(2, mon(11)));
  EXPECT_EQ(stow(w.team, w.box, 2, false), TR_OK);
  EXPECT_TRUE(!w.team.occupied(2));
  EXPECT_EQ(w.box.count(), 1);
  EXPECT_EQ(take(w.team, w.box, 11, false), TR_OK);
  EXPECT_TRUE(w.team.occupied(0));
  EXPECT_EQ(w.team.slot(0).uid, 11u);
  EXPECT_EQ(w.box.count(), 0);
  EXPECT_EQ(stow(w.team, w.box, 3, false), TR_BAD_INDEX);
  EXPECT_EQ(take(w.team, w.box, 4242, false), TR_BAD_INDEX);
}

static void testTransferLimits() {
  FakeFlash fl(PBX_FLASH_BYTES);
  Preferences nv;
  World w(fl);
  makeActive(w.pet);
  w.team.begin();
  w.box.begin();
  for (uint8_t i = 0; i < TEAM_SIZE; i++) EXPECT_TRUE(w.team.put(i, mon(100 + i)));
  EXPECT_TRUE(w.box.add(mon(500)) >= 0);
  EXPECT_EQ(take(w.team, w.box, 500, false), TR_TEAM_FULL);
  EXPECT_EQ(w.box.count(), 1);
  // pelny Pokebox
  for (uint32_t i = 1; i < PBX_CAPACITY; i++) w.box.add(mon(1000 + i));
  EXPECT_TRUE(w.box.full());
  EXPECT_EQ(stow(w.team, w.box, 0, false), TR_BOX_FULL);
  EXPECT_TRUE(w.team.occupied(0));
  // zablokowany Pokebox
  FakeFlash fl2(PBX_FLASH_BYTES);
  memset(fl2.mem.data(), 0x11, 32);
  World w2(fl2);
  w2.nv.putBool("init", true);
  makeActive(w2.pet);
  w2.team.begin();
  w2.box.begin();
  EXPECT_TRUE(w2.team.put(0, mon(5)));
  EXPECT_EQ(stow(w2.team, w2.box, 0, false), TR_UNAVAILABLE);
  EXPECT_TRUE(w2.team.occupied(0));
}

static void testStowFailureLeavesSourceAndBoxUntouched() {
  FakeFlash fl(PBX_FLASH_BYTES);
  Preferences nv;
  World w(fl);
  makeActive(w.pet);
  w.team.begin();
  w.box.begin();
  EXPECT_TRUE(w.team.put(0, mon(11)));
  fl.failErase = true;
  EXPECT_EQ(stow(w.team, w.box, 0, false), TR_WRITE_FAILED);
  EXPECT_TRUE(w.team.occupied(0));
  EXPECT_EQ(w.box.count(), 0);
  fl.failErase = false;
  // release() w druzynie nie powiodlo sie (NVS pelne): wstawienie do Pokeboksu jest cofniete
  PetTestAccess::prefs(w.pet).failRemoves = true;
  EXPECT_EQ(stow(w.team, w.box, 0, false), TR_WRITE_FAILED);
  PetTestAccess::prefs(w.pet).failRemoves = false;
  EXPECT_EQ(w.box.count(), 0);
  EXPECT_TRUE(w.team.occupied(0));
  EXPECT_EQ(stow(w.team, w.box, 0, false), TR_OK);
  // take: druzyna nie przyjmuje (NVS pelne) -> Pokebox nietkniety
  PetTestAccess::prefs(w.pet).failWrites = true;
  EXPECT_EQ(take(w.team, w.box, 11, false), TR_WRITE_FAILED);
  PetTestAccess::prefs(w.pet).failWrites = false;
  EXPECT_EQ(w.box.count(), 1);
  EXPECT_EQ(w.team.count(), 0);
}

// Suma osobnikow (aktywny + druzyna + Pokebox, bez duplikatow po uid) nigdy nie maleje.
static void expectNoLoss(Preferences nvs, const std::vector<uint8_t> &flashMem, const char *what, int step) {
  FakeFlash fl(PBX_FLASH_BYTES);
  Preferences nv;
  fl.mem = flashMem;
  World w(fl);
  PetTestAccess::prefs(w.pet) = nvs;
  PetTestAccess::prefs(w.pet).crashAfter = -1;
  w.boot();
  EXPECT_TRUE(w.box.state() == PBX_OK || w.box.state() == PBX_BLANK);
  bool a = w.pet.uid == UID_ACTIVE;
  bool m = w.team.hasUid(11) || w.box.find(11) >= 0;
  if (!a || !m) std::cerr << what << " krok " << step << " a=" << a << " m=" << m << "\n";
  EXPECT_TRUE(a);
  EXPECT_TRUE(m);
  EXPECT_TRUE(!(w.team.hasUid(11) && w.box.find(11) >= 0));  // po starcie nie ma duplikatu
  EXPECT_EQ(w.team.count() + w.box.count(), 1);
}

static void sweepTransfer(bool stowing, bool crashNvs) {
  for (int crash = 0; crash < 60; crash++) {
    FakeFlash fl(PBX_FLASH_BYTES);
  Preferences nv;
    World w(fl);
    makeActive(w.pet);
    w.team.begin();
    w.box.begin();
    if (stowing) EXPECT_TRUE(w.team.put(1, mon(11)));
    else EXPECT_TRUE(w.box.add(mon(11)) >= 0);
    if (crashNvs) PetTestAccess::prefs(w.pet).crashAfter = crash;
    else fl.crashAfter = crash;
    bool crashed = false;
    try {
      if (stowing) stow(w.team, w.box, 1, false);
      else take(w.team, w.box, 11, false);
    } catch (const PowerLoss &) {
      crashed = true;
    } catch (const FlashPowerLoss &) {
      crashed = true;
    }
    fl.crashAfter = -1;
    expectNoLoss(PetTestAccess::prefs(w.pet), fl.mem, stowing ? "stow" : "take", crash);
    if (!crashed) break;
  }
}

static void testTransferSurvivesPowerLossEverywhere() {
  sweepTransfer(true, false);
  sweepTransfer(true, true);
  sweepTransfer(false, false);
  sweepTransfer(false, true);
}

static void testReconcileDropsOnlyDuplicates() {
  FakeFlash fl(PBX_FLASH_BYTES);
  Preferences nv;
  World w(fl);
  makeActive(w.pet);
  w.team.begin();
  w.box.begin();
  EXPECT_TRUE(w.team.put(0, mon(21)));
  EXPECT_TRUE(w.box.add(mon(21)) >= 0);          // duplikat druzyny
  EXPECT_TRUE(w.box.add(mon(UID_ACTIVE)) >= 0);  // duplikat aktywnego
  EXPECT_TRUE(w.box.add(mon(33)) >= 0);          // prawdziwy mieszkaniec
  int opsBefore = fl.ops;
  EXPECT_EQ(reconcile(w.team, w.box), 2);
  EXPECT_EQ(fl.ops - opsBefore, 3);  // jeden zapis generacji: erase + 2 write (weryfikacja to odczyty)
  EXPECT_EQ(w.box.count(), 1);
  EXPECT_TRUE(w.box.find(33) >= 0);
  EXPECT_EQ(reconcile(w.team, w.box), 0);
  EXPECT_EQ(fl.ops - opsBefore, 3);  // brak duplikatow: brak zapisu
}

static Pet &dummyPet() {
  static Pet p;
  p.begin();
  return p;
}

static void testReleaseFromBox() {
  FakeFlash fl(PBX_FLASH_BYTES);
  Preferences nv;
  Pokebox box(fl, nv);
  box.begin();
  box.add(mon(1));
  box.add(mon(2));
  PetTeam noTeam(dummyPet());
  EXPECT_EQ(release(noTeam, box, 1), TR_OK);
  EXPECT_EQ(box.count(), 1);
  EXPECT_EQ(release(noTeam, box, 1), TR_BAD_INDEX);
  Pokebox again(fl, nv);
  again.begin();
  EXPECT_TRUE(again.find(1) < 0 && again.find(2) >= 0);
}

static void testFirstWriteInterruptedDoesNotBlock() {
  for (int crash = 0; crash < 4; crash++) {
    for (size_t torn : {size_t(0), size_t(5), size_t(15)}) {
      FakeFlash fl(PBX_FLASH_BYTES);
      Preferences nvs;
      fl.crashAfter = crash;
      fl.tornBytes = torn;
      try {
        Pokebox box(fl, nvs);
        box.begin();
        box.add(mon(1));
      } catch (const FlashPowerLoss &) {
      }
      fl.crashAfter = -1;
      Pokebox again(fl, nvs);
      again.begin();
      EXPECT_TRUE(again.writable());
      EXPECT_TRUE(again.add(mon(2)) >= 0);
      Pokebox final(fl, nvs);
      final.begin();
      EXPECT_EQ(final.state(), PBX_OK);
      EXPECT_TRUE(final.find(2) >= 0);
    }
  }
}

static void testNewerFormatIsNeverTouched() {
  FakeFlash fl(PBX_FLASH_BYTES);
  Preferences nvs;
  Pokebox box(fl, nvs);
  box.begin();
  box.add(mon(1));
  fl.mem[PBX_GEN_BYTES * 0 + 4] = 9;  // wersja formatu w gen 0 (jedyna poprawna): teraz "nowsza"
  nvs.clear();                         // nawet bez znacznika
  std::vector<uint8_t> before = fl.mem;
  Pokebox again(fl, nvs);
  again.begin();
  EXPECT_EQ(again.state(), PBX_NEWER);
  EXPECT_EQ(again.add(mon(2)), -1);
  EXPECT_TRUE(!again.format());
  EXPECT_TRUE(before == fl.mem);
}

static void testInvalidRecordSurvivesRewrite() {
  FakeFlash fl(PBX_FLASH_BYTES);
  Preferences nvs;
  {
    Pokebox box(fl, nvs);
    box.begin();
    box.add(mon(1));
    box.add(mon(2));
  }
  // rekord 0 staje sie "niepoprawny" (np. gatunek spoza dexu po downgrade) z poprawnym CRC generacji
  Pokebox patcher(fl, nvs);
  patcher.begin();
  PetSlot odd = mon(1);
  odd.speciesId = DEX_COUNT + 50;
  // przepisanie obrazu przez add/remove nie zna takiego rekordu, wiec wpisujemy go bezposrednio i liczymy CRC nowa generacja
  {
    FakeFlash raw(PBX_FLASH_BYTES);
    raw.mem = fl.mem;
    // winner: gen 1 (seq 2). Podmiana rekordu 0 i przeliczenie crc naglowka
    uint8_t *gen = raw.mem.data() + PBX_GEN_BYTES;
    memcpy(gen + PBX_HEADER_BYTES, &odd, sizeof(odd));
    uint32_t crc = petSlotCrcUpdate(PET_SLOT_CRC_INIT, gen, 12);
    crc = petSlotCrcUpdate(crc, gen + PBX_HEADER_BYTES, PBX_CAPACITY * sizeof(PetSlot));
    memcpy(gen + 12, &crc, 4);
    fl.mem = raw.mem;
  }
  Pokebox box(fl, nvs);
  box.begin();
  EXPECT_EQ(box.state(), PBX_OK);
  EXPECT_EQ(box.count(), 1);  // niepoprawny ukryty
  EXPECT_TRUE(box.add(mon(3)) >= 0);
  EXPECT_TRUE(box.removeUid(2));
  // surowy rekord 0 nadal jest w obrazie
  Pokebox after(fl, nvs);
  after.begin();
  PetSlot kept = after.at(0);
  EXPECT_TRUE(memcmp(&kept, &odd, sizeof(kept)) == 0);
  EXPECT_EQ(after.count(), 1);
  EXPECT_TRUE(after.find(3) >= 0);
}

static void testVerifyFailureInvalidatesNewHeader() {
  FakeFlash fl(PBX_FLASH_BYTES);
  Preferences nvs;
  Pokebox box(fl, nvs);
  box.begin();
  box.add(mon(1));  // seq 1 w gen 0
  // uszkodzenie "po zapisie": readback sie nie zgadza, bo flash nie zapisal ostatniej strony
  struct Glitch : FakeFlash {
    explicit Glitch(const std::vector<uint8_t> &m) : FakeFlash(m.size()) { mem = m; }
    bool write(uint32_t off, const void *d, size_t n) override {
      bool ok = FakeFlash::write(off, d, n);
      if (armed && off == PBX_GEN_BYTES) mem[PBX_GEN_BYTES + PBX_HEADER_BYTES + 3] ^= 0x10;  // po zapisie naglowka
      return ok;
    }
    bool armed = true;
  } g(fl.mem);
  Pokebox b2(g, nvs);
  b2.begin();
  EXPECT_EQ(b2.add(mon(2)), -1);
  EXPECT_EQ(b2.count(), 1);
  g.armed = false;
  Pokebox b3(g, nvs);
  b3.begin();
  EXPECT_EQ(b3.state(), PBX_OK);
  EXPECT_EQ(b3.count(), 1);  // uniewazniona generacja nie wygrywa
  EXPECT_TRUE(b3.add(mon(4)) >= 0);
  Pokebox b4(g, nvs);
  b4.begin();
  EXPECT_EQ(b4.count(), 2);
}

static void testTransferRefusedWhileBusy() {
  FakeFlash fl(PBX_FLASH_BYTES);
  World w(fl);
  makeActive(w.pet);
  w.team.begin();
  w.box.begin();
  EXPECT_TRUE(w.team.put(0, mon(11)));
  EXPECT_EQ(stow(w.team, w.box, 0, true), TR_BUSY);
  EXPECT_TRUE(w.team.occupied(0));
  EXPECT_EQ(w.box.count(), 0);
  EXPECT_EQ(stow(w.team, w.box, 0, false), TR_OK);
  EXPECT_EQ(take(w.team, w.box, 11, true), TR_BUSY);
  EXPECT_EQ(w.box.count(), 1);
}

static void testTakeOfDuplicateCleansItUp() {
  FakeFlash fl(PBX_FLASH_BYTES);
  World w(fl);
  makeActive(w.pet);
  w.team.begin();
  w.box.begin();
  EXPECT_TRUE(w.team.put(0, mon(11)));
  EXPECT_TRUE(w.box.add(mon(11)) >= 0);  // klon po nieudanym usunieciu
  EXPECT_EQ(take(w.team, w.box, 11, false), TR_BAD_INDEX);
  EXPECT_EQ(w.box.count(), 0);
  EXPECT_TRUE(w.team.occupied(0));
}

int main() {
  testBlankAndRoundTripFull();
  testDuplicateUidAndInvalidRejected();
  testAddSurvivesPowerLossAtEveryFlashOp();
  testCorruptedWinnerFallsBackToPrevious();
  testBothGenerationsCorruptBlocksWrites();
  testForeignAndNoPartition();
  testFlashErrorsRevertRam();
  testSequenceWrapStillPicksNewest();
  testNewerGenerationBesideValidBlocksWrites();
  testReadErrorBlocksInsteadOfRollingBack();
  testStowAndTakeHappyPath();
  testTransferLimits();
  testStowFailureLeavesSourceAndBoxUntouched();
  testTransferSurvivesPowerLossEverywhere();
  testReconcileDropsOnlyDuplicates();
  testReleaseFromBox();
  testFirstWriteInterruptedDoesNotBlock();
  testNewerFormatIsNeverTouched();
  testInvalidRecordSurvivesRewrite();
  testVerifyFailureInvalidatesNewHeader();
  testTransferRefusedWhileBusy();
  testTakeOfDuplicateCleansItUp();
  if (failures) {
    std::cerr << failures << " pokebox test failure(s)\n";
    return 1;
  }
  std::cout << "pokebox tests OK\n";
  return 0;
}
