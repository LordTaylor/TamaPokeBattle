// Kopie na karcie: rotacja, ochrona bogatszej gry, bledy i zanik zasilania w kazdym kroku.
#include <iostream>
#include <map>
#include <string>

#include "FakeFlash.h"
#include "backup_card.h"

uint32_t gMockMillis = 0;
SerialMock Serial;
static int failures = 0;
#define EXPECT_TRUE(e) do { if (!(e)) { std::cerr << "FEHLER: " << __LINE__ << ": " << #e << "\n"; failures++; } } while (0)

struct PetTestAccess { static Preferences &prefs(Pet &p) { return p.prefs; } };
using namespace backup_image;
using Bytes = std::vector<uint8_t>;
struct CardPowerLoss {};

struct FakeCard : CardFiles {
  std::map<std::string, Bytes> files;
  bool present = true, failWrite = false, corrupt = false;
  int budget = -1;
  bool cut() { if (budget < 0) return false; return budget-- == 0; }
  bool ready() override { return present; }
  bool makeDir(const char *) override { return true; }
  size_t read(const char *p, uint8_t *out, size_t cap) override {
    auto f = files.find(p);
    if (f == files.end() || f->second.size() > cap) return 0;
    std::copy(f->second.begin(), f->second.end(), out);
    return f->second.size();
  }
  bool write(const char *p, const uint8_t *d, size_t n) override {
    if (failWrite) return false;
    if (cut()) { files[p] = Bytes(d, d + n / 2); throw CardPowerLoss{}; }
    files[p] = Bytes(d, d + n);
    if (corrupt) files[p][n / 2] ^= 1;
    return true;
  }
  bool rename(const char *a, const char *b) override {
    if (cut()) throw CardPowerLoss{};
    if (!files.count(a) || files.count(b)) return false;
    files[b] = files[a];
    files.erase(a);
    return true;
  }
  bool remove(const char *p) override {
    if (cut()) throw CardPowerLoss{};
    return files.erase(p) > 0;
  }
};

constexpr uint32_t T0 = 1767225600, DAY = BackupCard::DAY;
static Bytes game(const char *nick, unsigned known, uint32_t created) {
  FakeFlash flash(PBX_FLASH_BYTES);
  Preferences marker;
  Pokebox box(flash, marker);
  Pet pet;
  PetTeam team(pet);
  pet.begin(); team.begin(); box.begin();
  pet.speciesId = 25; pet.uid = 77;
  strcpy(pet.nick, nick);
  pet.persist();
  Bytes dex(DEX_BITMAP_BYTES);
  for (unsigned i = 0; i < known; i++) dex[i / 8] |= 1 << i % 8;
  PetTestAccess::prefs(pet).putBytes("dexreg", dex.data(), dex.size());
  Bytes b(MAX_BYTES);
  BuildReport r;
  EXPECT_TRUE(build(PetTestAccess::prefs(pet), team, box, "t", created, b.data(), b.size(), r) == IMG_OK);
  b.resize(r.bytes);
  return b;
}
static bool save(FakeCard &card, const Bytes &b, uint32_t now) {
  BackupCard c(card);
  Bytes x(MAX_BYTES);
  c.scan(x.data());
  return c.save(b.data(), b.size(), now, x.data());
}
static unsigned count(FakeCard &card, const char *nick) {
  BackupCard c(card);
  Bytes x(MAX_BYTES);
  c.scan(x.data());
  unsigned n = 0;
  for (int i = 0; i < BackupCard::SLOTS; i++) n += c.copy(i).valid && !strcmp(c.copy(i).nick, nick);
  return n;
}

int main() {
  FakeCard card;
  Bytes x(MAX_BYTES);
  BackupCard c(card);
  c.scan(x.data());
  EXPECT_TRUE(c.newest() < 0 && c.due(T0) && c.worthChecking(T0) && !c.worthChecking(0));
  for (unsigned d = 0; d < 6; d++) EXPECT_TRUE(save(card, game(("D" + std::to_string(d)).c_str(), 100 + d, T0 + d * DAY), T0 + d * DAY));
  EXPECT_TRUE(card.files.size() == 3 && count(card, "D5") == 1 && count(card, "D4") == 1 && count(card, "D3") == 1);
  c.scan(x.data());
  EXPECT_TRUE(!c.due(T0 + 5 * DAY + 3600) && c.due(T0 + 6 * DAY));
  c.postpone(T0, 100);
  EXPECT_TRUE(!c.worthChecking(T0 + 99) && c.worthChecking(T0 + 100));

  // nowa, pusta gra przez tydzien: najbogatsza stara kopia zostaje
  for (unsigned d = 6; d < 13; d++) EXPECT_TRUE(save(card, game("NEW", 1, T0 + d * DAY), T0 + d * DAY));
  EXPECT_TRUE(count(card, "D5") == 1 && count(card, "NEW") == 3 && card.files.size() == 4);
  // zegar cofniety o rok: nowe kopie i tak sie wymieniaja, zamiast nadpisywac same siebie
  for (unsigned d = 0; d < 3; d++) EXPECT_TRUE(save(card, game("BACK", 200, T0 - 365 * DAY + d * DAY), T0 - 365 * DAY + d * DAY));
  EXPECT_TRUE(count(card, "BACK") == 3 && count(card, "D5") == 1);

  // bledy karty nie ruszaja starych kopii
  const auto before = card.files;
  card.failWrite = true;
  EXPECT_TRUE(!save(card, game("X", 300, T0), T0));
  card.failWrite = false; card.corrupt = true;
  EXPECT_TRUE(!save(card, game("X", 300, T0), T0));
  card.corrupt = false;
  EXPECT_TRUE(card.files == before);
  card.present = false;
  EXPECT_TRUE(!save(card, game("X", 300, T0), T0));
  card.present = true;

  // zanik zasilania po kazdej operacji: ginie najwyzej najstarsza kopia
  FakeCard full;
  for (unsigned d = 0; d < 3; d++) save(full, game("OLD", 100, T0 + d * DAY), T0 + d * DAY);
  for (unsigned known : { 100u, 5u }) {
    bool finished = false;
    for (int b = 0; !finished; b++) {
      FakeCard s = full;
      s.budget = b;
      try { finished = save(s, game("NEXT", known, T0 + 3 * DAY), T0 + 3 * DAY); } catch (CardPowerLoss &) {}
      s.budget = -1;
      EXPECT_TRUE(count(s, "OLD") >= 2);
      EXPECT_TRUE(save(s, game("NEXT", known, T0 + 3 * DAY), T0 + 3 * DAY));
      EXPECT_TRUE(b < 20);
      if (b >= 20) break;
    }
  }
  BackupCard l(full);
  l.scan(x.data());
  EXPECT_TRUE(l.load((uint8_t)l.newest(), x.data()) > 0 && l.load(BackupCard::KEPT, x.data()) == 0);
  full.files.begin()->second[200] ^= 1;
  EXPECT_TRUE(l.load(0, x.data()) == 0);
  if (!failures) std::cout << "backup_card_tests: OK\n";
  return failures != 0;
}
