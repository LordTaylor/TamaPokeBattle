#include "backup_card.h"
#include <string.h>
#include "backup_codec.h"

using namespace backup_image;

namespace {
constexpr char DIR[] = "/backup", TEMP[] = "/backup/new.tmp";
constexpr const char *PATHS[BackupCard::SLOTS] = { "/backup/auto1.tbk", "/backup/auto2.tbk", "/backup/auto3.tbk", "/backup/older.tbk" };

BackupCard::Copy describe(const uint8_t *data, size_t n) {
  BackupCard::Copy c;
  Info info;
  if (!n || parse(data, n, info) != IMG_OK) return c;
  c.valid = true;
  c.created = info.header.created;
  c.species = info.header.activeSpecies;
  c.team = info.header.teamCount;
  c.box = info.header.boxCount;
  KeyRecord r;
  if (findRecord(info, "nick", r) && r.length < sizeof(c.nick)) memcpy(c.nick, r.data, r.length);
  if (findRecord(info, "dexreg", r))
    for (uint16_t i = 0; i < r.length; i++) c.known += (uint16_t)__builtin_popcount(r.data[i]);
  if (findRecord(info, "dexeb", r) && r.length == EAST_DEX_BYTES)  // the raised marks come first
    c.known += (uint16_t)(__builtin_popcount(r.data[0]) + __builtin_popcount(r.data[1]));
  return c;
}
}  // namespace

void BackupCard::scan(uint8_t *buffer) {
  for (uint8_t i = 0; i < SLOTS; i++) copies[i] = files.ready() ? describe(buffer, files.read(PATHS[i], buffer, MAX_BYTES)) : Copy{};
}

int8_t BackupCard::newest() const {
  int8_t best = -1;
  for (int8_t i = 0; i < DAILY; i++)
    if (copies[i].valid && (best < 0 || copies[i].created > copies[best].created)) best = i;
  return best;
}

bool BackupCard::due(uint32_t now) const {
  const int8_t last = newest();
  return last < 0 || copies[last].created / DAY != now / DAY;
}

// Kopia z przyszlosci powstala przed cofnieciem zegara, wiec jest starsza od wszystkich nowych.
uint8_t BackupCard::oldest(uint32_t now) const {
  auto age = [&](uint8_t i) { return !copies[i].valid ? 0xFFFFFFFFu : now - copies[i].created; };
  uint8_t best = 0;
  for (uint8_t i = 1; i < DAILY; i++)
    if (age(i) > age(best)) best = i;
  return best;
}

bool BackupCard::save(const uint8_t *data, size_t n, uint32_t now, uint8_t *check) {
  const Copy fresh = describe(data, n);
  if (!fresh.valid || !files.ready()) return false;
  files.makeDir(DIR);
  if (!files.write(TEMP, data, n) || files.read(TEMP, check, MAX_BYTES) != n || memcmp(check, data, n)) {
    files.remove(TEMP);
    return false;
  }
  uint8_t slot = oldest(now);
  // ta gra zna mniej gatunkow niz ktoras z kopii: to inna gra, wiec najbogatsza kopie odkladamy na bok
  int8_t richest = -1;
  for (int8_t i = 0; i < DAILY; i++)
    if (copies[i].valid && (richest < 0 || copies[i].known > copies[richest].known)) richest = i;
  if (richest >= 0 && copies[richest].known > fresh.known &&
      (!copies[KEPT].valid || copies[richest].known >= copies[KEPT].known)) {
    files.remove(PATHS[KEPT]);
    if (files.rename(PATHS[richest], PATHS[KEPT])) {
      copies[KEPT] = copies[richest];
      copies[richest] = Copy{};
      slot = (uint8_t)richest;
    }
  }
  files.remove(PATHS[slot]);
  if (!files.rename(TEMP, PATHS[slot])) {
    copies[slot] = Copy{};
    return false;
  }
  copies[slot] = fresh;
  return true;
}

size_t BackupCard::load(uint8_t slot, uint8_t *buffer) {
  if (slot >= SLOTS || !files.ready()) return 0;
  const size_t n = files.read(PATHS[slot], buffer, MAX_BYTES);
  return describe(buffer, n).valid ? n : 0;
}
