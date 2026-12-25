#include <algorithm>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <regex>
#include <set>
#include <sstream>
#include <sys/mman.h>
#include <unistd.h>

#include "FakeFlash.h"
#include "backup_image.h"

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

using namespace backup_image;
using Bytes = std::vector<uint8_t>;

static PetSlot mon(uint32_t uid, int16_t species = 7) {
  PetSlot s = makeFreshSlot(species, uid % 3 == 0, true, uid, 1, 2, 3);
  s.ageMinutes = uid * 7;
  if (uid % 5 == 0) s.flags |= SLOT_FLAG_FAVORITE;
  snprintf(s.nick, sizeof(s.nick), "n%u", (unsigned)(uid % 1000));
  return s;
}

// Kompletna gra: aktywny, druzyna i Pokebox
struct World {
  FakeFlash flash{ PBX_FLASH_BYTES };
  Preferences marker;
  Pet pet;
  PetTeam team{ pet };
  Pokebox box{ flash, marker };

  explicit World(unsigned members = 2, unsigned boxed = 3, bool egg = false) {
    pet.begin();
    if (!egg) {
      pet.speciesId = 389;
      pet.uid = 0xABCDEF01;
      pet.hat = HAT_CROWN;
      pet.favorite = true;
      pet.ageMinutes = 6344;
      strcpy(pet.nick, "VERITY");
    }
    pet.battleWins = 43;
    pet.stepsTotal = 123456;
    PetTestAccess::save(pet);
    nvs().putUChar("lang", 6);  // ustawienia zapisuja inne moduly
    nvs().putUChar("sndm", 2);
    nvs().putBool("snd", true);
    nvs().putBool("psave", true);
    team.begin();
    for (unsigned i = 0; i < members; i++) EXPECT_TRUE(team.put((uint8_t)i, mon(1000 + i)));
    box.begin();
    for (unsigned i = 0; i < boxed; i++) EXPECT_TRUE(box.add(mon(1 + i, (int16_t)(1 + i % DEX_COUNT))) >= 0);
  }
  Preferences &nvs() { return PetTestAccess::prefs(pet); }
  Result make(Bytes &out, BuildReport &rep) {
    out.assign(MAX_BYTES, 0xAA);
    const Result r = build(nvs(), team, box, "1.38.0-world", 1767225600, out.data(), out.size(), rep);
    out.resize(rep.bytes);
    return r;
  }
  Bytes image() {
    Bytes b;
    BuildReport rep;
    EXPECT_EQ(make(b, rep), IMG_OK);
    return b;
  }
};

static const BackupKey &spec(const char *name) {
  for (const BackupKey &k : BACKUP_KEYS)
    if (!strcmp(k.name, name)) return k;
  std::cerr << "brak klucza " << name << "\n";
  std::abort();
}

// Kopia danych konczaca sie tuz przed zablokowana strona pamieci: odczyt za koncem pliku przerywa test
static const uint8_t *guarded(const Bytes &b) {
  static const size_t page = (size_t)sysconf(_SC_PAGESIZE);
  static const size_t room = (MAX_BYTES / page + 2) * page;
  static uint8_t *area = [] {
    void *m = mmap(nullptr, room + page, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
    if (m == MAP_FAILED || mprotect(static_cast<uint8_t *>(m) + room, page, PROT_NONE)) std::abort();
    return static_cast<uint8_t *>(m);
  }();
  uint8_t *at = area + room - b.size();
  if (!b.empty()) memcpy(at, b.data(), b.size());
  return at;
}

static Result check(const Bytes &b, Info *out = nullptr) {
  Info info;
  const Result r = parse(guarded(b), b.size(), info);
  if (out) parse(b.data(), b.size(), *out);  // wskazniki w wyniku maja przezyc nastepne wywolanie
  return r;
}

// Po recznej zmianie danych: poprawia dlugosc oraz wszystkie sumy, zeby test doszedl do walidacji wartosci
static void reseal(Bytes &b) {
  Header h;
  memcpy(&h, b.data(), sizeof(h));
  h.total = (uint32_t)b.size();
  memcpy(b.data(), &h, sizeof(h));
  size_t at = h.headerBytes;
  for (int i = 0; i < h.sections; i++) {
    SectionHeader s;
    memcpy(&s, b.data() + at, sizeof(s));
    s.crc = crc32(b.data() + at + sizeof(s), s.length);
    memcpy(b.data() + at, &s, sizeof(s));
    at += sizeof(s) + s.length;
  }
  const uint32_t crc = crc32(b.data(), b.size() - 4);
  memcpy(b.data() + b.size() - 4, &crc, 4);
}

static size_t keyOffset(const Bytes &b, const char *name) {  // pozycja nazwy klucza w obrazie
  const std::string rec = std::string(1, (char)strlen(name)) + name;
  const auto it = std::search(b.begin(), b.end(), rec.begin(), rec.end());
  EXPECT_TRUE(it != b.end());
  return (size_t)(it - b.begin()) + 1;
}

static void setKey(Bytes &b, const char *name, uint32_t v, size_t n) {
  memcpy(b.data() + keyOffset(b, name) + strlen(name) + 3, &v, n);
  reseal(b);
}

static void editHeader(Bytes &b, void (*edit)(Header &)) {
  Header h;
  memcpy(&h, b.data(), sizeof(h));
  edit(h);
  memcpy(b.data(), &h, sizeof(h));
  reseal(b);
}

// ---- zgodnosc z zawartoscia gry ----

static void expectSameWorld(World &w, const Info &info) {
  for (const BackupKey &k : BACKUP_KEYS) {
    Value v;
    const bool present = find(info, k, v);
    EXPECT_EQ(present, w.nvs().isKey(k.name));
    if (!present) continue;
    if (k.type == BK_BLOB) {
      Bytes raw(w.nvs().getBytesLength(k.name));
      w.nvs().getBytes(k.name, raw.data(), raw.size());
      EXPECT_TRUE(raw == Bytes(v.data, v.data + v.length));
    } else if (k.type == BK_STR) {
      char text[32];
      w.nvs().getString(k.name, text, sizeof(text));
      EXPECT_TRUE(std::string(text) == std::string((const char *)v.data, v.length));
    } else {
      const int64_t want = k.type == BK_I16 ? (int64_t)w.nvs().getShort(k.name) : (int64_t)w.nvs().getUInt(k.name);
      EXPECT_EQ(v.num, want);
    }
  }
  for (uint8_t i = 0; i < TEAM_SIZE; i++) {
    const PetSlot a = slotAt(info.team, i), b = w.team.slot(i);
    EXPECT_TRUE(memcmp(&a, &b, sizeof(a)) == 0);
  }
  EXPECT_EQ(info.header.boxCount, w.box.count());
  for (uint16_t i = 0; i < info.header.boxCount; i++) {
    const PetSlot a = slotAt(info.box, i);
    const int16_t at = w.box.find(a.uid);
    EXPECT_TRUE(at >= 0 && memcmp(&a, &w.box.at((uint16_t)at), sizeof(a)) == 0);
  }
}

static void testRoundTrip() {
  {
    World w(0,0,true);
    EXPECT_TRUE(w.pet.chooseEastStarter(EAST_FIRST+6));
    EXPECT_TRUE(w.team.put(0,mon(456,EAST_FIRST)));
    EXPECT_TRUE(w.box.add(mon(789,PET_COUNT))>=0);
    Bytes b=w.image();
    Info info;
    EXPECT_EQ(check(b,&info),IMG_OK);
    EXPECT_EQ(info.header.activeSpecies,EAST_FIRST+6);
    expectSameWorld(w,info);
  }
  const unsigned sizes[] = { 0, 1, 399, 400 };
  for (unsigned n : sizes) {
    World w(n % 6, n);
    const Bytes b = w.image();
    Info info;
    EXPECT_EQ(check(b, &info), IMG_OK);
    EXPECT_TRUE(info.hasBox);
    EXPECT_EQ(info.header.activeSpecies, 389);
    EXPECT_EQ(info.header.created, 1767225600u);
    EXPECT_TRUE(std::string(info.header.fw) == "1.38.0-world");
    EXPECT_EQ(info.unknownKeys, 0);
    expectSameWorld(w, info);
  }
}

// East Blue marks travel in the copy, and a copy made before they existed still loads.
static void testEastDexIsOptional() {
  World w(1, 1);
  w.pet.registerCaught(EAST_FIRST, true);
  Bytes b = w.image();
  Info info;
  EXPECT_EQ(check(b, &info), IMG_OK);
  Value v;
  EXPECT_TRUE(find(info, spec("dexeb"), v));
  PetTestAccess::prefs(w.pet).remove("dexeb");
  const Bytes old = w.image();
  EXPECT_EQ(check(old, &info), IMG_OK);
  EXPECT_EQ(info.unknownKeys, 0);
  b[keyOffset(b, "dexeb")] = 'X';  // what an older game sees: a key it does not know
  reseal(b);
  EXPECT_EQ(check(b, &info), IMG_OK);
  EXPECT_EQ(info.unknownKeys, 1);
}

static void testFullGameFits() {
  World w(TEAM_SIZE, PBX_CAPACITY);
  const size_t n = w.image().size();
  EXPECT_TRUE(n < 20 * 1024);
  std::cout << "  pelna kolekcja: " << n << " B\n";
  Bytes small(n - 1);
  BuildReport rep;
  EXPECT_EQ(build(w.nvs(), w.team, w.box, "x", 0, small.data(), small.size(), rep), IMG_TOO_BIG);
  EXPECT_EQ(rep.bytes, 0u);
  // dokladnie wymagany rozmiar wystarcza i nic nie jest pisane za buforem
  Bytes exact(n + 16, 0x77);
  EXPECT_EQ(build(w.nvs(), w.team, w.box, "x", 0, exact.data(), n, rep), IMG_OK);
  for (size_t i = n; i < exact.size(); i++) EXPECT_EQ(exact[i], 0x77);
}

static void testEgg() {
  World w(1, 1, true);
  Info info;
  EXPECT_EQ(check(w.image(), &info), IMG_OK);
  EXPECT_EQ(info.header.activeSpecies, -1);
}

static void testMissingKeyIsAbsent() {
  World w;
  w.nvs().remove("sndm");
  Value v;
  Info info;
  const Bytes b = w.image();
  EXPECT_EQ(check(b, &info), IMG_OK);
  EXPECT_TRUE(!find(info, spec("sndm"), v));
  EXPECT_TRUE(find(info, spec("hat"), v));
  EXPECT_EQ(v.num, HAT_CROWN);
  w.nvs().remove("uid");
  Bytes none;
  BuildReport rep;
  EXPECT_EQ(w.make(none, rep), IMG_MISSING);
  EXPECT_TRUE(std::string(rep.what) == "uid");
}

// ---- uszkodzenia ----

static void testEveryBrokenByteAndCut() {
  const Bytes good = World(3, 2).image();
  for (size_t i = 0; i < good.size(); i++) {
    Bytes b = good;
    b[i] ^= 0x20;
    EXPECT_TRUE(check(b) != IMG_OK);
  }
  for (size_t n = 0; n < good.size(); n++) EXPECT_TRUE(check(Bytes(good.begin(), good.begin() + n)) != IMG_OK);
  Bytes longer = good;
  longer.push_back(0);
  EXPECT_EQ(check(longer), IMG_DAMAGED);
  EXPECT_EQ(check(Bytes(MAX_BYTES + 1, 0)), IMG_NOT_BACKUP);
  Info info;
  EXPECT_EQ(parse(nullptr, 100, info), IMG_NOT_BACKUP);
}

// Poprawne sumy, ale popsuta budowa: parser nie moze wyjsc poza bufor (patrz guarded()) ani przyjac pliku z bledna dlugoscia
static void testResealedStructure() {
  const Bytes good = World(3, 2).image();
  const size_t keysAt = sizeof(Header);
  std::set<size_t> flags;  // flagi znanej sekcji nic nie znacza, wiec ich zmiana jest nieszkodliwa
  for (size_t at = keysAt; at < good.size() - 4;) {
    SectionHeader s;
    memcpy(&s, good.data() + at, sizeof(s));
    flags.insert(at + 2);
    flags.insert(at + 3);
    at += sizeof(s) + s.length;
  }
  EXPECT_EQ(flags.size(), 6u);
  for (size_t i = keysAt; i < good.size() - 4; i++) {
    if (flags.count(i)) continue;
    for (uint8_t value : { 0x00, 0x7F, 0xFF }) {
      Bytes b = good;
      b[i] = value;
      const uint32_t crc = crc32(b.data(), b.size() - 4);  // tylko suma calosci
      memcpy(b.data() + b.size() - 4, &crc, 4);
      if (b != good) EXPECT_TRUE(check(b) != IMG_OK);  // lapie to suma sekcji albo budowa
    }
  }
  SectionHeader s;
  memcpy(&s, good.data() + keysAt, sizeof(s));
  for (size_t i = 0; i < s.length; i++) {
    for (uint8_t value : { 0x00, 0x7F, 0xFF }) {
      Bytes b = good;
      b[keysAt + sizeof(s) + i] = value;
      reseal(b);
      check(b);  // wynik dowolny, wazny brak wyjscia poza bufor
    }
  }
}

static void testVersions() {
  const Bytes good = World().image();
  Bytes b = good;
  editHeader(b, [](Header &h) { h.minReader = FORMAT + 1; });
  EXPECT_EQ(check(b), IMG_NEWER);
  b = good;
  editHeader(b, [](Header &h) { h.dexCount = PET_COUNT + 1; });
  EXPECT_EQ(check(b), IMG_NEWER);
  b = good;
  b.insert(b.begin() + sizeof(Header), 5, 0xEE);  // dluzszy naglowek z przyszlosci
  editHeader(b, [](Header &h) { h.headerBytes += 5; });
  EXPECT_EQ(check(b), IMG_OK);
  for (uint16_t n : { (uint16_t)0, (uint16_t)(sizeof(Header) - 1), (uint16_t)0xFFFF }) {
    b = good;
    memcpy(b.data() + offsetof(Header, headerBytes), &n, 2);
    const uint32_t crc = crc32(b.data(), b.size() - 4);
    memcpy(b.data() + b.size() - 4, &crc, 4);
    EXPECT_EQ(check(b), IMG_DAMAGED);
  }
  b = good;
  editHeader(b, [](Header &h) { h.format = FORMAT + 1; });  // nowszy, ale zgodny wstecz
  EXPECT_EQ(check(b), IMG_OK);
  Pet old;
  old.begin();
  Bytes v4(Pet::BACKUP_MAX_BYTES);
  v4.resize(old.exportBackup(v4.data(), v4.size()));
  EXPECT_EQ(check(v4), IMG_NOT_BACKUP);

  for (bool required : { false, true }) {  // nieznana sekcja
    b = good;
    const SectionHeader extra = { 99, (uint16_t)(required ? SEC_REQUIRED : 0), 3, 0 };
    const uint8_t *raw = reinterpret_cast<const uint8_t *>(&extra);
    Bytes add(raw, raw + sizeof(extra));
    add.insert(add.end(), { 1, 2, 3 });
    b.insert(b.end() - 4, add.begin(), add.end());
    editHeader(b, [](Header &h) { h.sections++; });
    EXPECT_EQ(check(b), required ? IMG_NEWER : IMG_OK);
  }
}

// ---- wartosci ----

static void testValues() {
  const Bytes good = World().image();
  struct Case { const char *key; uint32_t value; size_t bytes; };
  const Case rejected[] = {
    { "dexn", 0, 2 }, { "dexn", PET_COUNT + 1, 2 }, { "dexn", 0xFFFE, 2 }, { "eggT2", 0, 2 },
    { "eggT2", DEX_COUNT + 1, 2 }, { "cerp", CER_FAREWELL, 1 }, { "init", 0, 1 }, { "uid", 0, 4 },
  };
  for (const Case &c : rejected) {
    Bytes b = good;
    setKey(b, c.key, c.value, c.bytes);
    Info info;
    EXPECT_EQ(check(b, &info), IMG_BAD_VALUE);
    EXPECT_TRUE(std::string(info.what) == c.key);
  }
  struct Fix { const char *key; uint32_t value; size_t bytes; int64_t want; };
  const Fix fixed[] = {
    { "full", 250, 1, 100 }, { "poop", 9, 1, 3 }, { "gatk", 0, 1, 90 }, { "gspe", 200, 1, 110 },
    { "exsite", 7, 1, 0xFF }, { "exsite", 2, 1, 2 }, { "age", 0xFFFFFFFF, 4, 0x7FFFFFFF },
  };
  for (const Fix &f : fixed) {
    Bytes b = good;
    setKey(b, f.key, f.value, f.bytes);
    Info info;
    Value v;
    EXPECT_EQ(check(b, &info), IMG_OK);
    EXPECT_TRUE(find(info, spec(f.key), v));
    EXPECT_EQ(v.num, f.want);
  }
  // NUL w srodku imienia
  Bytes b = good;
  b[keyOffset(b, "nick") + 4 + 3 + 1] = 0;
  reseal(b);
  EXPECT_EQ(check(b), IMG_BAD_VALUE);
  // klucz nieznany tej wersji gry jest pomijany, a brak wymaganego odrzuca plik
  b = good;
  b[keyOffset(b, "hat")] = 'X';
  reseal(b);
  Info info;
  EXPECT_EQ(check(b, &info), IMG_OK);
  EXPECT_EQ(info.unknownKeys, 1);
  b = good;
  b[keyOffset(b, "dexreg")] = 'X';
  reseal(b);
  EXPECT_EQ(check(b), IMG_MISSING);
  // zly typ
  b = good;
  b[keyOffset(b, "bwin") + 4] = BK_U32;
  reseal(b);
  EXPECT_EQ(check(b), IMG_BAD_VALUE);
}

static void testCreatures() {
  World w(2, 3);
  const Bytes good = w.image();
  Info info;
  EXPECT_EQ(check(good, &info), IMG_OK);
  const size_t team = (size_t)(info.team - info.keys) + sizeof(Header) + sizeof(SectionHeader);
  const size_t box = (size_t)(info.box - info.keys) + sizeof(Header) + sizeof(SectionHeader);
  auto put = [](Bytes &b, size_t at, const PetSlot &s) { memcpy(b.data() + at, &s, sizeof(s)); reseal(b); };

  Bytes b = good;
  put(b, team + sizeof(PetSlot), mon(1000));  // dwa razy w druzynie
  EXPECT_EQ(check(b), IMG_DUPLICATE);
  b = good;
  put(b, box, mon(1001));  // druzyna i Pokebox
  EXPECT_EQ(check(b), IMG_DUPLICATE);
  b = good;
  put(b, box, mon(0xABCDEF01));  // aktywny i Pokebox
  EXPECT_EQ(check(b), IMG_DUPLICATE);
  b = good;
  put(b, box, mon(2));  // dwa razy w Pokeboksie
  EXPECT_EQ(check(b), IMG_DUPLICATE);
  b = good;
  put(b, team, mon(5, PET_COUNT + 1));  // gatunek spoza tej wersji nie moze trafic do druzyny
  EXPECT_EQ(check(b), IMG_BAD_VALUE);
  b = good;
  put(b, box, mon(2, PET_COUNT + 1));  // w Pokeboksie zostaje nietkniety, nawet z powtorzonym uid
  EXPECT_EQ(check(b, &info), IMG_OK);
  EXPECT_EQ(info.boxUnknown, 1);
  b = good;
  put(b, box, PetSlot{});
  EXPECT_EQ(check(b), IMG_BAD_VALUE);
  b = good;
  editHeader(b, [](Header &h) { h.teamCount = 5; });
  EXPECT_EQ(check(b), IMG_BAD_VALUE);
  b = good;
  editHeader(b, [](Header &h) { h.activeSpecies = 1; });
  EXPECT_EQ(check(b), IMG_BAD_VALUE);
  b = good;
  editHeader(b, [](Header &h) { h.boxCount = 2; });
  EXPECT_EQ(check(b), IMG_DAMAGED);
}

// ---- eksport z uszkodzonej gry ----

static void testExportDropsDuplicates() {
  World w(2, 3);
  EXPECT_TRUE(w.box.add(mon(1000)) >= 0);        // kopia z druzyny
  EXPECT_TRUE(w.box.add(mon(0xABCDEF01)) >= 0);  // kopia aktywnego
  Bytes b;
  BuildReport rep;
  EXPECT_EQ(w.make(b, rep), IMG_OK);
  EXPECT_EQ(rep.duplicates, 2);
  Info info;
  EXPECT_EQ(check(b, &info), IMG_OK);
  EXPECT_EQ(info.header.boxCount, 3);
  EXPECT_EQ(info.header.teamCount, 2);

  World same(2, 0);  // aktywny lezy tez w slocie druzyny (przerwana zamiana przy pelnym NVS)
  same.pet.uid = 1000;
  PetTestAccess::save(same.pet);
  EXPECT_EQ(same.make(b, rep), IMG_OK);
  EXPECT_EQ(rep.duplicates, 1);
  EXPECT_EQ(check(b, &info), IMG_OK);
  EXPECT_EQ(info.header.teamCount, 1);
  EXPECT_EQ(slotAt(info.team, 1).uid, 1001u);
}

static void testExportReportsDamagedTeam() {
  World w(2, 0);
  const uint8_t junk[44] = { 1, 2, 3 };
  w.nvs().putBytes("team1", junk, sizeof(junk));
  PetTeam reloaded(w.pet);
  reloaded.begin();
  Bytes b(MAX_BYTES);
  BuildReport rep;
  EXPECT_EQ(build(w.nvs(), reloaded, w.box, "x", 0, b.data(), b.size(), rep), IMG_OK);
  EXPECT_EQ(rep.damagedTeam, 1);
  b.resize(rep.bytes);
  Info info;
  EXPECT_EQ(check(b, &info), IMG_OK);
  EXPECT_EQ(info.header.damagedTeam, 1);
}

static void testExportWithoutBox() {
  World w(2, 3);
  w.flash.mem[100] ^= 1;  // jedna generacja
  w.flash.mem[PBX_GEN_BYTES + 100] ^= 1;
  w.box.begin();
  EXPECT_EQ(w.box.state(), PBX_CORRUPT);
  Info info;
  EXPECT_EQ(check(w.image(), &info), IMG_OK);
  EXPECT_TRUE(!info.hasBox);
  EXPECT_EQ(info.header.boxCount, 0);
  Info empty;  // pusty, ale sprawny Pokebox to co innego niz brak Pokeboksu
  EXPECT_EQ(check(World(0, 0).image(), &empty), IMG_OK);
  EXPECT_TRUE(empty.hasBox);
}

static void testExportKeepsUnknownBoxRecords() {
  World w(0, 2);
  Pokebox writer(w.flash, w.marker);
  writer.begin();
  const_cast<PetSlot &>(writer.at(0)).speciesId = PET_COUNT + 5;  // rekord z nowszej gry
  EXPECT_TRUE(writer.setFavorite(2, true));                       // zapis generacji
  w.box.begin();
  EXPECT_EQ(w.box.count(), 1);
  Info info;
  const Bytes b = w.image();
  EXPECT_EQ(check(b, &info), IMG_OK);
  EXPECT_EQ(info.header.boxCount, 2);
  EXPECT_EQ(info.boxUnknown, 1);
  const PetSlot kept = slotAt(info.box, 0);
  EXPECT_TRUE(memcmp(&kept, &w.box.at(0), sizeof(kept)) == 0);
}

// ---- tabela ----

static void testTableCoversGame() {
  std::set<std::string> known;
  std::map<std::string, BackupKeyType> types;
  for (const BackupKey &k : BACKUP_KEYS) {
    EXPECT_TRUE(known.insert(k.name).second);
    EXPECT_TRUE(strlen(k.name) <= 15);
    types[k.name] = k.type;
  }
  for (const char *k : BACKUP_SKIPPED) EXPECT_TRUE(known.insert(k).second);

  World w(5, 0);
  for (const std::string &k : w.nvs().keys())
    if (!known.count(k)) { std::cerr << "klucz spoza tabeli kopii: " << k << "\n"; failures++; }

  // Caly kod: kazdy put* z nazwa klucza musi byc w tabeli (z tym samym typem) albo na liscie wyjatkow
  const std::map<std::string, BackupKeyType> calls = {
    { "Bool", BK_BOOL }, { "UChar", BK_U8 }, { "UShort", BK_U16 }, { "Short", BK_I16 },
    { "UInt", BK_U32 }, { "String", BK_STR }, { "Bytes", BK_BLOB },
  };
  // stale zamiast napisow: tbadge i pvpbat (tabela), teamN i teamsw (wyjatki), init Pokeboksu (inna przestrzen NVS)
  const std::set<std::string> constants = { "PVP_BADGE_KEY", "PVP_BATTLE_KEY", "SLOT_KEYS[i]", "JOURNAL_KEY", "MARKER_KEY",
                                             "k.name" };  // backup_restore: klucze z samej tabeli
  const std::regex call(R"re([.>]put(Bool|Char|UChar|Short|UShort|Int|UInt|Long|ULong|Long64|ULong64|Float|Double|String|Bytes)\(\s*([^,]+),)re");
  size_t found = 0;
  for (const auto &entry : std::filesystem::recursive_directory_iterator("../firmware")) {
    const auto ext = entry.path().extension();
    if (entry.path().string().find("diagnostics") != std::string::npos) continue;  // tylko kompilacja testowa, wlasna przestrzen
    if (entry.path().filename().string().rfind("._", 0) == 0) continue;
    if (ext != ".cpp" && ext != ".h" && ext != ".ino") continue;
    std::stringstream text;
    text << std::ifstream(entry.path()).rdbuf();
    const std::string code = text.str();
    for (std::sregex_iterator it(code.begin(), code.end(), call), end; it != end; ++it) {
      found++;
      const std::string kind = (*it)[1], arg = (*it)[2];
      if (arg[0] != '"') {
        if (!constants.count(arg)) { std::cerr << "nieznana stala klucza " << arg << " w " << entry.path() << "\n"; failures++; }
        continue;
      }
      const std::string key = arg.substr(1, arg.size() - 2);
      if (!known.count(key)) { std::cerr << "klucz spoza tabeli kopii: " << key << " w " << entry.path() << "\n"; failures++; }
      if (types.count(key) && (!calls.count(kind) || calls.at(kind) != types[key])) {
        std::cerr << "zly typ klucza " << key << "\n"; failures++;
      }
    }
  }
  EXPECT_TRUE(found > 90);
}

static void testCrc() {
  EXPECT_EQ(crc32("123456789", 9), 0xCBF43926u);  // znana wartosc CRC-32
  EXPECT_EQ(crc32("6789", 4, crc32("12345", 5)), 0xCBF43926u);
}

int main() {
  testCrc();
  testRoundTrip();
  testEastDexIsOptional();
  testFullGameFits();
  testEgg();
  testMissingKeyIsAbsent();
  testEveryBrokenByteAndCut();
  testResealedStructure();
  testVersions();
  testValues();
  testCreatures();
  testExportDropsDuplicates();
  testExportReportsDamagedTeam();
  testExportWithoutBox();
  testExportKeepsUnknownBoxRecords();
  testTableCoversGame();
  if (failures) {
    std::cerr << failures << " bledow w backup_tests\n";
    return 1;
  }
  std::cout << "backup_tests: OK\n";
  return 0;
}
