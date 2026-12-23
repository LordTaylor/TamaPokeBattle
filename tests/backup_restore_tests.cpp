#include <algorithm>
#include <cstring>
#include <iostream>
#include <string>

#include "FakeFlash.h"
#include "backup_codec.h"
#include "backup_usb.h"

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
  auto actual_ = (actual); \
  auto expected_ = (expected); \
  if (!(actual_ == expected_)) { \
    std::cerr << "FEHLER: " << __FILE__ << ":" << __LINE__ << ": " << #actual \
              << " war " << +actual_ << ", erwartet " << +expected_ << "\n"; \
    failures++; \
  } \
} while (0)

struct PetTestAccess {
  static Preferences &prefs(Pet &p) { return p.prefs; }
};

using namespace backup_image;
using Bytes = std::vector<uint8_t>;
constexpr uint32_t NOW = 1767225600;

static PetSlot mon(uint32_t uid, int16_t species = 7) {
  PetSlot s = makeFreshSlot(species, uid % 3 == 0, true, uid, 1, 2, 3);
  s.ageMinutes = uid * 7;
  snprintf(s.nick, sizeof(s.nick), "n%u", (unsigned)(uid % 1000));
  return s;
}

// Wycinek jednego flash: tak jak EspPartitionFlash
class Window : public PokeboxFlash {
public:
  Window(FakeFlash &flash, uint32_t start, uint32_t size) : flash(flash), start(start), size(size) {}
  bool present() const override { return flash.present(); }
  bool read(uint32_t off, void *out, size_t n) override { return off + n <= size && flash.read(start + off, out, n); }
  bool erase(uint32_t off, size_t n) override { return off + n <= size && flash.erase(start + off, n); }
  bool write(uint32_t off, const void *d, size_t n) override { return off + n <= size && flash.write(start + off, d, n); }
private:
  FakeFlash &flash;
  uint32_t start, size;
};

// To, co przezywa wylaczenie zasilania
struct Storage {
  FakeFlash flash{ PBX_FLASH_BYTES + BackupStore::STAGE_BYTES };
  Preferences nvs, marker, journal;
  void setBudget(int *b) { flash.budget = nvs.budget = marker.budget = journal.budget = b; }
};

// Wlaczona plytka na danym Storage. Pet trzyma wlasne NVS, dlatego gra dziala na nim, a wynik wraca do Storage.
struct Console {
  Storage &s;
  Window boxFlash{ s.flash, 0, PBX_FLASH_BYTES };
  Window stage{ s.flash, PBX_FLASH_BYTES, BackupStore::STAGE_BYTES };
  Pokebox box{ boxFlash, s.marker };
  BackupStore store{ stage, boxFlash, s.journal, s.nvs, s.marker, box };
  Pet pet;
  PetTeam team{ pet };
  explicit Console(Storage &s) : s(s) {}

  // Jak setup(): konczy przywracanie. BOOT_RESTART = trzeba wlaczyc jeszcze raz.
  BackupStore::Boot resume(bool crashed = false) {
    Bytes buffer(MAX_BYTES);
    store.begin();
    return store.runPending(buffer.data(), crashed);
  }
  void play() {
    PetTestAccess::prefs(pet) = s.nvs;
    pet.begin();
    team.begin();
    box.begin();
  }
  void save() {
    pet.persist();
    s.nvs = PetTestAccess::prefs(pet);
  }
};

static BackupStore::Boot start(Storage &s, bool crashed = false) {
  BackupStore::Boot r = Console(s).resume(crashed);
  if (r == BackupStore::BOOT_RESTART) EXPECT_EQ(Console(s).resume(), BackupStore::BOOT_NOTHING);
  return r;
}

// Cala tresc gry w porownywalnej postaci: klucze, druzyna i Pokebox
static Bytes digest(Storage &s) {
  Console c(s);
  c.box.begin();
  Bytes b(MAX_BYTES);
  b.resize(snapshot(s.nvs, c.box, "x", 0, b.data(), b.size()));
  if (c.box.state() == PBX_CORRUPT || c.box.state() == PBX_FOREIGN) b.insert(b.end(), s.flash.mem.begin(), s.flash.mem.begin() + PBX_FLASH_BYTES);
  return b;
}

static Storage game(const char *nick, uint32_t firstUid, unsigned members, unsigned boxed, int16_t species = 25) {
  Storage s;
  Console c(s);
  c.play();
  c.pet.speciesId = species;
  c.pet.uid = firstUid;
  c.pet.battleWins = (uint16_t)(firstUid / 10);
  c.pet.ageMinutes = 600;
  strcpy(c.pet.nick, nick);
  c.pet.persist();
  for (unsigned i = 0; i < members; i++) EXPECT_TRUE(c.team.put((uint8_t)i, mon(firstUid + 1 + i)));
  Bytes records(boxed * sizeof(PetSlot) + 1);
  for (unsigned i = 0; i < boxed; i++) {
    const PetSlot m = mon(firstUid + 100 + i, (int16_t)(1 + i % DEX_COUNT));
    memcpy(records.data() + i * sizeof(m), &m, sizeof(m));
  }
  EXPECT_TRUE(c.box.replaceAll(records.data(), (uint16_t)boxed));
  s.nvs = PetTestAccess::prefs(c.pet);
  s.nvs.remove("seen");
  // obie gry maja sie roznic w prawie kazdym kluczu, a czesci kluczy w jednej z nich nie ma
  uint32_t v = firstUid;
  for (const BackupKey &k : BACKUP_KEYS) {
    v += 13;
    if (k.rule == BK_REJECT || !strcmp(k.name, "exend")) continue;
    if (k.type == BK_U16) s.nvs.putUShort(k.name, (uint16_t)v);
    if (k.type == BK_U32 && k.max == BK_U32_ANY) s.nvs.putUInt(k.name, v);
    if (!k.required && k.type == BK_U8 && k.min == 0 && (v / 13 + firstUid / 1000) % 4 == 0) s.nvs.remove(k.name);
  }
  return s;
}

static Bytes fileOf(Storage &s) {
  Console c(s);
  c.play();
  Bytes b(MAX_BYTES);
  BuildReport rep;
  EXPECT_EQ(build(s.nvs, c.team, c.box, "1.38.0-world", NOW, b.data(), b.size(), rep), IMG_OK);
  b.resize(rep.bytes);
  return b;
}

static Bytes prepared(Console &c, const Bytes &file, Prepare expected = PREP_OK, PrepareReport *out = nullptr) {
  Info info;
  EXPECT_EQ(parse(file.data(), file.size(), info), IMG_OK);
  Bytes b(MAX_BYTES);
  PrepareReport rep;
  PetSlot active;
  if (!c.pet.isEgg()) active = c.pet.snapshot();
  EXPECT_EQ(prepare(info, c.pet.isEgg() ? nullptr : &active, c.team, c.box, NOW, b.data(), b.size(), rep), expected);
  b.resize(rep.bytes);
  if (out) *out = rep;
  return b;
}

static BackupStore::Stage commit(Storage &s, const Bytes &target) {
  Console c(s);
  c.store.begin();
  c.box.begin();
  Bytes now(MAX_BYTES);
  now.resize(snapshot(s.nvs, c.box, "now", NOW, now.data(), now.size()));
  return c.store.commit(target.data(), target.size(), now.data(), now.size());
}

static BackupStore::Stage undo(Storage &s) {
  Console c(s);
  c.store.begin();
  c.box.begin();
  Bytes now(MAX_BYTES);
  now.resize(snapshot(s.nvs, c.box, "now", NOW, now.data(), now.size()));
  return c.store.commitUndo(now.data(), now.size());
}

static Bytes targetFor(Storage &s, const Bytes &file) {
  Console c(s);
  c.play();
  return prepared(c, file);
}

static void corruptBox(Storage &s) {
  s.marker.putBool("init", true);
  for (uint32_t i = 0; i < PBX_FLASH_BYTES; i += 97) s.flash.mem[i] ^= 0x21;
  Console c(s);
  c.box.begin();
  EXPECT_TRUE(!c.box.writable());
}

static void testRestoreAndUndo() {
  Storage a = game("ALFA", 1000, 4, 30), b = game("BETA", 5000, 1, 7);
  const Bytes wantA = digest(a), wantB = digest(b);
  EXPECT_TRUE(wantA != wantB);
  EXPECT_EQ(commit(b, targetFor(b, fileOf(a))), BackupStore::ST_OK);
  EXPECT_TRUE(digest(b) == wantB);  // decyzja niczego jeszcze nie wpisuje
  EXPECT_EQ(commit(b, wantA), BackupStore::ST_PENDING);
  EXPECT_EQ(start(b), BackupStore::BOOT_RESTART);
  EXPECT_TRUE(digest(b) == wantA);  // takze puste kulki: z czterech stworkow nie zostaje zaden stary
  Console played(b);
  EXPECT_EQ(played.resume(), BackupStore::BOOT_NOTHING);
  EXPECT_EQ(played.store.last(), BackupStore::LAST_APPLIED);
  played.play();
  EXPECT_TRUE(!strcmp(played.pet.nick, "ALFA"));
  EXPECT_EQ(played.team.count(), 4);
  EXPECT_EQ(played.box.count(), 30);

  // cofniecie po dalszej grze: zagrany tydzien zostaje do odzyskania
  played.pet.battleWins = 777;
  played.save();
  b.nvs.remove("seen");
  const Bytes week = digest(b);
  EXPECT_EQ(undo(b), BackupStore::ST_OK);
  EXPECT_EQ(start(b), BackupStore::BOOT_RESTART);
  EXPECT_TRUE(digest(b) == wantB);
  EXPECT_EQ(undo(b), BackupStore::ST_OK);
  EXPECT_EQ(start(b), BackupStore::BOOT_RESTART);
  EXPECT_TRUE(digest(b) == week);

  Storage egg = game("ALFA", 1000, 2, 3), fresh;
  Console(fresh).play();
  Console f(fresh);
  f.play();
  f.save();
  EXPECT_EQ(commit(fresh, targetFor(fresh, fileOf(egg))), BackupStore::ST_OK);  // nowa plytka
  EXPECT_EQ(start(fresh), BackupStore::BOOT_RESTART);
  EXPECT_TRUE(digest(fresh) == digest(egg));
}

// Zanik zasilania po kazdej kolejnej operacji flash i NVS: zawsze caly stary albo caly nowy stan.
static void sweep(const Storage &base, const Bytes &target, const Bytes &before, const Bytes &after, bool viaUndo) {
  int olds = 0, news = 0, n = 0;
  for (;; n++) {
    Storage s = base;
    int budget = n;
    bool lost = false;
    s.setBudget(&budget);
    try {
      const auto r = viaUndo ? undo(s) : commit(s, target);
      EXPECT_EQ(r, BackupStore::ST_OK);
      Console(s).resume();
    } catch (const PowerLoss &) {
      lost = true;
    } catch (const FlashPowerLoss &) {
      lost = true;
    }
    s.setBudget(nullptr);
    // kolejne zaniki pod rzad, za kazdym razem w innym miejscu
    for (int again = 0; lost && again < 3; again++) {
      budget = (n * 7 + again * 31) % 60;
      s.setBudget(&budget);
      try {
        Console(s).resume();
      } catch (const PowerLoss &) {
      } catch (const FlashPowerLoss &) {
      }
      s.setBudget(nullptr);
    }
    EXPECT_TRUE(start(s) != BackupStore::BOOT_FAILED);
    const Bytes got = digest(s);
    if (got == before) olds++;
    else if (got == after) news++;
    else {
      std::cerr << "FEHLER: mieszanka po operacji " << n << "\n";
      failures++;
    }
    EXPECT_EQ(s.flash.writeViolations, 0);
    if (!lost) break;
  }
  EXPECT_TRUE(olds >= 3 && news >= 40);
  std::cout << "  zanik zasilania: " << n << " punktow, " << olds << " stary, " << news << " nowy\n";
}

static void testPowerLoss() {
  Storage a = game("ALFA", 1000, 4, 12), b = game("BETA", 5000, 2, 7);
  const Bytes wantA = digest(a), wantB = digest(b), target = targetFor(b, fileOf(a));
  sweep(b, target, wantB, wantA, false);
  EXPECT_EQ(commit(b, target), BackupStore::ST_OK);
  EXPECT_EQ(start(b), BackupStore::BOOT_RESTART);
  sweep(b, target, wantA, wantB, true);
  Storage broken = game("GAMA", 7000, 2, 5);
  corruptBox(broken);
  sweep(broken, target, digest(broken), wantA, false);
}

// Zanik zasilania takze w trakcie wycofywania
static void testRollback(bool damagedBox) {
  Storage a = game("ALFA", 1000, 4, 12), b = game("BETA", 5000, 2, 7);
  if (damagedBox) corruptBox(b);
  const Bytes before = digest(b), after = digest(a);
  EXPECT_EQ(commit(b, targetFor(b, fileOf(a))), BackupStore::ST_OK);
  int left = 0;
  const auto failing = [&left](const char *key) { return !strcmp(key, "bwin") && left-- > 0; };
  for (int n = 0;; n++) {
    Storage s = b;
    left = 6;  // trzy proby po dwa zapisy
    s.nvs.failPut = failing;
    int budget = n;
    s.setBudget(&budget);
    bool lost = false;
    try {
      EXPECT_EQ(Console(s).resume(), BackupStore::BOOT_RESTART);
    } catch (const PowerLoss &) {
      lost = true;
    } catch (const FlashPowerLoss &) {
      lost = true;
    }
    s.setBudget(nullptr);
    s.nvs.failPut = nullptr;
    EXPECT_TRUE(start(s) != BackupStore::BOOT_FAILED);
    const Bytes got = digest(s);
    EXPECT_TRUE(got == before || got == after);
    if (lost) continue;
    EXPECT_TRUE(got == before);
    Console c(s);
    c.store.begin();
    EXPECT_EQ(c.store.last(), BackupStore::LAST_ROLLED_BACK);
    EXPECT_EQ(undo(s), BackupStore::ST_NO_UNDO);
    break;
  }
}

static void testFailures() {
  Storage a = game("ALFA", 1000, 4, 12), b = game("BETA", 5000, 2, 7);
  const Bytes before = digest(b), after = digest(a), target = targetFor(b, fileOf(a));

  // blad przed decyzja: nic sie nie zmienia, gra dziala dalej
  for (int kind = 0; kind < 4; kind++) {
    Storage s = b;
    if (kind == 0) s.flash.failErase = true;
    if (kind == 1) s.flash.failWrite = true;
    if (kind == 2) s.journal.failPut = [](const char *) { return true; };
    if (kind == 3) s.flash.hasPartition = false;
    const auto r = commit(s, target);
    EXPECT_TRUE(r == (kind == 3 ? BackupStore::ST_NO_FLASH : BackupStore::ST_WRITE_FAILED));
    s.flash.failErase = s.flash.failWrite = false;
    s.flash.hasPartition = true;
    s.journal.failPut = nullptr;
    EXPECT_EQ(start(s), BackupStore::BOOT_NOTHING);
    EXPECT_TRUE(digest(s) == before);
  }

  EXPECT_EQ(commit(b, target), BackupStore::ST_OK);
  {  // pelne NVS przez caly start: ani wpisac, ani wycofac; po naprawie wraca stary stan
    Storage s = b;
    s.nvs.failPut = [](const char *) { return true; };
    EXPECT_EQ(Console(s).resume(), BackupStore::BOOT_FAILED);
    EXPECT_EQ(Console(s).resume(), BackupStore::BOOT_FAILED);
    s.nvs.failPut = nullptr;
    EXPECT_EQ(start(s), BackupStore::BOOT_RESTART);
    EXPECT_TRUE(digest(s) == before);
  }
  {  // klucze nie daja sie kasowac
    Storage s = b;
    s.nvs.putUInt("favid", 5);
    s.nvs.failRemoves = true;
    EXPECT_TRUE(Console(s).resume() != BackupStore::BOOT_NOTHING);
    s.nvs.failRemoves = false;
    EXPECT_TRUE(start(s) != BackupStore::BOOT_FAILED);
    EXPECT_TRUE(digest(s) == before || digest(s) == after);
  }
  {  // flash nie daje sie czytac: ekran bledu, a potem wycofanie
    Storage s = b;
    s.flash.failRead = true;
    EXPECT_EQ(Console(s).resume(), BackupStore::BOOT_FAILED);
    s.flash.failRead = false;
    EXPECT_EQ(start(s), BackupStore::BOOT_RESTART);
    EXPECT_TRUE(digest(s) == before);
  }
  {  // uszkodzony obraz docelowy
    Storage s = b;
    s.flash.mem[PBX_FLASH_BYTES + BackupStore::AREA_BYTES + 300] ^= 1;
    EXPECT_EQ(start(s), BackupStore::BOOT_RESTART);
    EXPECT_TRUE(digest(s) == before);
  }
  {  // awaria programu w trakcie wpisywania: od razu wycofanie, a awaria w wycofaniu zatrzymuje petle
    Storage s = b;
    EXPECT_EQ(start(s, true), BackupStore::BOOT_RESTART);
    EXPECT_TRUE(digest(s) == before);
    s = b;
    s.flash.failErase = true;
    EXPECT_EQ(Console(s).resume(true), BackupStore::BOOT_FAILED);  // dziennik jest juz w fazie wycofania
    s.flash.failErase = false;
    EXPECT_EQ(Console(s).resume(true), BackupStore::BOOT_FAILED);
    EXPECT_EQ(start(s), BackupStore::BOOT_RESTART);
    EXPECT_TRUE(digest(s) == before);
  }
  {  // dziennik innej wersji gry: praca w toku zatrzymuje start, zakonczona nie przeszkadza
    Storage s = b;
    const uint8_t working[] = { 9, BackupStore::APPLY, 0, 0 }, finished[] = { 9, BackupStore::IDLE, 0, 0 };
    s.journal.putBytes("job", working, sizeof(working));
    EXPECT_EQ(Console(s).resume(), BackupStore::BOOT_FAILED);
    EXPECT_EQ(commit(s, target), BackupStore::ST_PENDING);
    s.journal.putBytes("job", finished, sizeof(finished));
    EXPECT_EQ(Console(s).resume(), BackupStore::BOOT_NOTHING);
    EXPECT_EQ(commit(s, target), BackupStore::ST_OK);
  }
  {  // dziennika nie da sie zamknac: bez restartu, nastepny start konczy prace
    Storage s = b;
    s.journal.failPut = [](const char *) { return true; };
    EXPECT_EQ(Console(s).resume(), BackupStore::BOOT_FAILED);
    s.journal.failPut = nullptr;
    EXPECT_EQ(start(s), BackupStore::BOOT_RESTART);
    EXPECT_TRUE(digest(s) == after);
  }
  {  // WIPE zapomina o wszystkim
    Storage s = b;
    Console c(s);
    c.store.begin();
    EXPECT_TRUE(c.store.clear());
    EXPECT_EQ(start(s), BackupStore::BOOT_NOTHING);
    EXPECT_EQ(undo(s), BackupStore::ST_NO_UNDO);
  }
}

static void testDamagedBoxUndo() {
  Storage a = game("ALFA", 1000, 4, 12), b = game("BETA", 5000, 2, 7);
  corruptBox(b);
  const Bytes broken = digest(b), after = digest(a);
  EXPECT_EQ(commit(b, targetFor(b, fileOf(a))), BackupStore::ST_OK);
  EXPECT_EQ(start(b), BackupStore::BOOT_RESTART);
  EXPECT_TRUE(digest(b) == after);
  Storage again = b;
  EXPECT_EQ(undo(b), BackupStore::ST_OK);
  EXPECT_EQ(start(b), BackupStore::BOOT_RESTART);
  EXPECT_TRUE(digest(b) == broken);  // bajt w bajt
  EXPECT_EQ(undo(b), BackupStore::ST_OK);
  EXPECT_EQ(start(b), BackupStore::BOOT_RESTART);
  EXPECT_TRUE(digest(b) == after);
  corruptBox(again);  // uszkodzony drugi raz: surowe bajty sa juz zajete
  EXPECT_EQ(undo(again), BackupStore::ST_RAW_IN_USE);
  EXPECT_EQ(start(again), BackupStore::BOOT_NOTHING);
}

// Slotu z nowszej gry ta wersja nie rozumie, ale cofniecie oddaje go bajt w bajt
static void testUnknownTeamSlot() {
  Storage a = game("ALFA", 1000, 4, 12), b = game("BETA", 5000, 2, 7);
  const Bytes strange(60, 0x5C);
  b.nvs.putBytes("team4", strange.data(), strange.size());
  EXPECT_EQ(commit(b, targetFor(b, fileOf(a))), BackupStore::ST_OK);
  EXPECT_EQ(start(b), BackupStore::BOOT_RESTART);
  EXPECT_TRUE(!b.nvs.isKey("team4"));
  EXPECT_EQ(undo(b), BackupStore::ST_OK);
  EXPECT_EQ(start(b), BackupStore::BOOT_RESTART);
  Bytes back(strange.size());
  EXPECT_EQ(b.nvs.getBytesLength("team4"), strange.size());
  b.nvs.getBytes("team4", back.data(), back.size());
  EXPECT_TRUE(back == strange);
}

static int64_t keyOf(const Bytes &image, const char *name) {
  Info info;
  EXPECT_EQ(parseStored(image.data(), image.size(), info), IMG_OK);
  for (const BackupKey &k : BACKUP_KEYS) {
    KeyRecord r;
    if (!strcmp(k.name, name)) return findRecord(info, name, r) ? readNumber(k.type, r.data) : -1;
  }
  return -2;
}

static void testPrepare() {
  Storage a = game("ALFA", 1000, 2, 3), b = game("BETA", 5000, 2, 7);
  a.nvs.putUInt("exend", NOW + 90u * 24 * 3600);
  a.nvs.putUChar("exmins", 60);
  a.nvs.putUChar("tatk", 250);
  PetSlot odd = mon(1001);
  odd.trAtk = odd.geneAtk = odd.bond = odd.poops = 255;
  odd.geneDef = 0;
  odd.ageMinutes = 0xFFFFFFFF;
  EXPECT_TRUE(PetTeam::writeStored(a.nvs, 0, odd));
  Console c(b);
  c.play();
  const Bytes full = prepared(c, fileOf(a));
  EXPECT_EQ(keyOf(full, "exend"), (int64_t)NOW + 3600);
  EXPECT_EQ(keyOf(full, "tatk"), 100);
  EXPECT_EQ(keyOf(full, "seen"), -2);
  Info info;
  EXPECT_EQ(parse(full.data(), full.size(), info), IMG_OK);
  const PetSlot s = slotAt(info.team, 0);
  EXPECT_EQ(s.trAtk, 100);
  EXPECT_EQ(s.geneAtk, 110);
  EXPECT_EQ(s.geneDef, 90);
  EXPECT_EQ(s.poops, 3);
  EXPECT_EQ(s.ageMinutes, 0x7FFFFFFFu);
  EXPECT_EQ(info.header.boxCount, 3);

  // kopia bez Pokeboksu: obecny zostaje, a obecny aktywny i druzyna przenosza sie do niego
  Storage noBox = a;
  corruptBox(noBox);
  const Bytes file = fileOf(noBox);
  PrepareReport rep;
  const Bytes merged = prepared(c, file, PREP_OK, &rep);
  EXPECT_TRUE(rep.boxKept);
  EXPECT_EQ(rep.displaced, 3);
  EXPECT_EQ(parse(merged.data(), merged.size(), info), IMG_OK);
  EXPECT_EQ(info.header.boxCount, 10);
  EXPECT_EQ(info.header.teamCount, 2);

  // stworek z Pokeboksu, ktory w kopii jest w druzynie, nie powtarza sie
  Storage moved = game("BETA", 5000, 2, 7);
  Console m(moved);
  m.play();
  EXPECT_TRUE(m.box.add(mon(1001)) >= 0);
  const Bytes once = prepared(m, file, PREP_OK, &rep);
  EXPECT_EQ(parse(once.data(), once.size(), info), IMG_OK);
  EXPECT_EQ(info.header.boxCount, 10);

  Storage crowded = game("BETA", 5000, 2, PBX_CAPACITY - 2);
  Console full400(crowded);
  full400.play();
  prepared(full400, file, PREP_BOX_FULL);
  Storage locked = game("BETA", 5000, 2, 7);
  corruptBox(locked);
  Console l(locked);
  l.play();
  prepared(l, file, PREP_BOX_LOCKED);
}

// --- protokol USB ---
static std::vector<std::string> sent;
static const char *busyReason = nullptr;
static uint32_t freeEntries = 281;
static int liveBuffers = 0, restoring = 0;

static BackupUsb::Platform platform() {
  BackupUsb::Platform p;
  p.firmware = "1.38.0-world";
  p.send = [](const char *line) { sent.push_back(line); };
  p.now = [] { return NOW; };
  p.busy = [] { return busyReason; };
  p.freeEntries = [] { return freeEntries; };
  p.allocate = [](size_t n) { liveBuffers++; return new uint8_t[n]; };
  p.release = [](uint8_t *b) { liveBuffers--; delete[] b; };
  p.restoring = [] { restoring++; };
  return p;
}

struct Usb {
  Console c;
  BackupUsb usb;
  explicit Usb(Storage &s, bool failed = false) : c(s), usb(platform(), failed ? s.nvs : PetTestAccess::prefs(c.pet), c.pet, c.team, c.box, c.store) {
    c.store.begin();
    if (failed) usb.setFailed();
    else c.play();
  }
  std::string ask(const std::string &line, BackupUsb::Result expected = BackupUsb::HANDLED) {
    sent.clear();
    EXPECT_EQ(usb.handle(line.c_str(), gMockMillis), expected);
    EXPECT_EQ(sent.size(), 1u);
    return sent.empty() ? "" : sent[0];
  }
  Bytes download(const std::string &get = "BKGET") {
    unsigned bytes = 0, crc = 0;
    const std::string head = ask(get);
    EXPECT_EQ(sscanf(head.c_str(), "BK GET bytes=%u crc=%x", &bytes, &crc), 2);
    Bytes out;
    while (out.size() < bytes) {
      const size_t n = std::min<size_t>(BackupUsb::CHUNK_BYTES, bytes - out.size());
      const std::string line = ask("BKREAD " + std::to_string(out.size()) + " " + std::to_string(n));
      unsigned at, count, sum;
      int text = 0;
      if (sscanf(line.c_str(), "BK DATA %u %u %x %n", &at, &count, &sum, &text) != 3) break;
      uint8_t chunk[BackupUsb::CHUNK_BYTES];
      size_t got;
      EXPECT_TRUE(backup_usb::decode64(line.c_str() + text, chunk, sizeof(chunk), got));
      EXPECT_EQ(got, n);
      EXPECT_EQ(crc32(chunk, got), sum);
      out.insert(out.end(), chunk, chunk + got);
    }
    EXPECT_EQ(imageId(out.data(), out.size()), crc);
    return out;
  }
  static std::string chunkLine(const Bytes &file, size_t at, size_t n) {
    std::string text((n + 2) / 3 * 4 + 1, 0);
    text.resize(backup_usb::encode64(file.data() + at, n, &text[0]));
    char head[40];
    snprintf(head, sizeof(head), "BKWRITE %u %08x ", (unsigned)at, (unsigned)crc32(file.data() + at, n));
    return head + text;
  }
  std::string upload(const Bytes &file) {
    char crc[12];
    snprintf(crc, sizeof(crc), "%08x", (unsigned)imageId(file.data(), file.size()));
    EXPECT_TRUE(ask("BKPUT " + std::to_string(file.size()) + " " + crc) == "BK PUT ok");
    for (size_t at = 0; at < file.size(); at += BackupUsb::CHUNK_BYTES)
      ask(chunkLine(file, at, std::min<size_t>(BackupUsb::CHUNK_BYTES, file.size() - at)));
    return crc;
  }
};

static bool has(const std::string &line, const char *part) { return line.find(part) != std::string::npos; }

// Dwa rozne obrazy nie moga miec tej samej sumy w dzienniku ani w potwierdzeniu
static void testImageId() {
  Storage a = game("ALFA", 1000, 4, 12), b = game("BETA", 5000, 4, 12);
  const Bytes x = fileOf(a), y = fileOf(b);
  EXPECT_EQ(crc32(x.data(), x.size()), crc32(y.data(), y.size()));  // dlatego nie calosc
  EXPECT_TRUE(imageId(x.data(), x.size()) != imageId(y.data(), y.size()));
  Usb u(a);
  u.upload(x);
  char other[24];
  snprintf(other, sizeof(other), "BKCOMMIT %08x", (unsigned)imageId(y.data(), y.size()));
  EXPECT_TRUE(u.ask(other) == "BK ERR crc");
  u.ask("BKEND");
}

static void testUsb() {
  Storage a = game("ALFA", 1000, 4, 30), b = game("BETA", 5000, 1, 7);
  Bytes file, wantB;
  {
    Usb u(a);
    EXPECT_TRUE(has(u.ask("BKINFO 42"), "BK INFO n=42 proto=1 fw=1.38.0-world state=ready import=ready active=25 team=4 box=30 boxstate=ok"));
    file = u.download();
    EXPECT_EQ(u.usb.handle("SAVEGET", 0), BackupUsb::NOT_MINE);
    a.nvs = PetTestAccess::prefs(u.c.pet);  // BKGET najpierw zapisuje stan gry
    EXPECT_TRUE(u.ask("BKNOPE") == "BK ERR unknown");
    EXPECT_TRUE(u.ask("BKREAD 0 1025") == "BK ERR args");
    EXPECT_TRUE(u.ask("BKREAD 4294967295 10") == "BK ERR range");
    EXPECT_TRUE(u.ask("BKEND") == "BK END ok");
    EXPECT_TRUE(u.ask("BKREAD 0 10") == "BK ERR range");
    busyReason = "trade";
    EXPECT_TRUE(u.ask("BKGET") == "BK ERR busy trade");
    busyReason = nullptr;
  }
  EXPECT_EQ(liveBuffers, 0);
  Info info;
  EXPECT_EQ(parse(file.data(), file.size(), info), IMG_OK);
  {
    Usb u(b);
    EXPECT_TRUE(u.ask("BKCHECK") == "BK ERR no-file");
    EXPECT_TRUE(u.ask("BKWRITE 0 0 AAAA") == "BK ERR no-file");
    EXPECT_TRUE(u.ask("BKPUT 99999 0") == "BK ERR too-big");
    EXPECT_TRUE(u.ask("BKUNDO") == "BK ERR no-undo");
    char put[40];
    snprintf(put, sizeof(put), "BKPUT %u %08x", (unsigned)file.size(), (unsigned)imageId(file.data(), file.size()));
    u.ask(put);
    u.usb.tick(gMockMillis - 1);  // zegar petli sprzed polecenia nie zwalnia bufora
    EXPECT_TRUE(u.ask(Usb::chunkLine(file, 1024, 100)) == "BK ERR gap");
    std::string bad = Usb::chunkLine(file, 0, 1024);
    bad[bad.size() - 9] ^= 1;
    EXPECT_TRUE(u.ask(bad) == "BK ERR chunk");
    EXPECT_TRUE(u.ask(Usb::chunkLine(file, 0, 1024)) == "BK WRITE 1024");
    EXPECT_TRUE(u.ask(Usb::chunkLine(file, 0, 1024)) == "BK WRITE 1024");  // powtorka
    EXPECT_TRUE(u.ask("BKCHECK") == "BK ERR incomplete");
    Bytes broken = file;
    broken[200] ^= 1;
    u.upload(broken);
    EXPECT_TRUE(u.ask("BKCHECK") == "BK ERR damaged");
    const std::string crc = u.upload(file);
    const std::string check = u.ask("BKCHECK");
    EXPECT_TRUE(has(check, "active=25 team=4 box=30"));
    EXPECT_TRUE(has(check, "now_team=1 now_box=7"));
    EXPECT_TRUE(u.ask("BKCOMMIT 1234") == "BK ERR crc");
    EXPECT_TRUE(u.ask("BKRETRY") == "BK ERR unknown");
    freeEntries = 20;
    EXPECT_TRUE(u.ask("BKCOMMIT " + crc) == "BK ERR nvs-full");
    freeEntries = 281;
    gMockMillis += BackupUsb::IDLE_MS + 1;
    u.usb.tick(gMockMillis);
    EXPECT_EQ(liveBuffers, 0);
    EXPECT_TRUE(u.ask("BKCOMMIT " + crc) == "BK ERR no-file");
    u.upload(file);
    EXPECT_EQ(restoring, 0);
    EXPECT_TRUE(u.ask("BKCOMMIT " + crc, BackupUsb::RESTART) == "BK COMMIT ok");
    EXPECT_EQ(restoring, 1);
    EXPECT_TRUE(has(u.ask("BKINFO 1"), "state=pending"));
    b.nvs = PetTestAccess::prefs(u.c.pet);
    wantB = digest(b);
    u.ask("BKEND");
  }
  EXPECT_EQ(start(b), BackupStore::BOOT_RESTART);
  EXPECT_TRUE(digest(b) == digest(a));
  {
    Usb u(b);
    EXPECT_TRUE(has(u.ask("BKINFO 2"), "last=applied"));
    unsigned crc = 0;
    const std::string summary = u.ask("BKUNDO");
    EXPECT_EQ(sscanf(summary.c_str(), "BK UNDO crc=%x", &crc), 1);
    EXPECT_TRUE(has(summary, "team=1 box=7 rawbox=0"));
    EXPECT_TRUE(u.ask("BKUNDO 1") == "BK ERR crc");
    char line[24];
    snprintf(line, sizeof(line), "BKUNDO %08x", crc);
    u.ask(line, BackupUsb::RESTART);
    b.nvs = PetTestAccess::prefs(u.c.pet);
  }
  {  // ekran bledu: tylko odczyt obrazow i ponowienie
    Storage s = b;
    Usb u(s, true);
    EXPECT_TRUE(has(u.ask("BKINFO 3"), "state=restore-failed"));
    EXPECT_TRUE(u.ask("BKGET") == "BK ERR busy restore-failed");
    EXPECT_TRUE(u.ask("BKPUT 100 0") == "BK ERR restore-failed");
    EXPECT_TRUE(u.ask("BKUNDO") == "BK ERR restore-failed");
    EXPECT_TRUE(!u.download("BKGET PREV").empty());
    EXPECT_TRUE(!u.download("BKGET NEXT").empty());
    u.ask("BKRETRY", BackupUsb::RESTART);
    u.ask("BKEND");
  }
  EXPECT_EQ(start(b), BackupStore::BOOT_RESTART);
  EXPECT_TRUE(digest(b) == wantB);
  EXPECT_EQ(liveBuffers, 0);
}

static void testBase64() {
  uint8_t in[9], out[9];
  for (size_t i = 0; i < sizeof(in); i++) in[i] = (uint8_t)(i * 53 + 200);
  for (size_t n = 1; n <= sizeof(in); n++) {
    char text[16];
    size_t got = 0;
    EXPECT_EQ(backup_usb::encode64(in, n, text), strlen(text));
    EXPECT_TRUE(backup_usb::decode64(text, out, n, got));
    EXPECT_TRUE(got == n && !memcmp(in, out, n));
    if (n > 1) EXPECT_TRUE(!backup_usb::decode64(text, out, n - 1, got));
  }
  size_t got;
  for (const char *bad : { "", "A", "AAA", "A===", "====", "AA=A", "AA*A", "AAAA=" })
    EXPECT_TRUE(!backup_usb::decode64(bad, out, sizeof(out), got));
}

int main() {
  testRestoreAndUndo();
  testPowerLoss();
  testRollback(false);
  testRollback(true);
  testFailures();
  testDamagedBoxUndo();
  testUnknownTeamSlot();
  testImageId();
  testPrepare();
  testUsb();
  testBase64();
  if (failures) {
    std::cerr << failures << " Fehler\n";
    return 1;
  }
  std::cout << "backup_restore_tests: OK\n";
}
