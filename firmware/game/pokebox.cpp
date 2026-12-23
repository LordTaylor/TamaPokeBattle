#include "pokebox.h"
#include "dex.h"
#include <stddef.h>
#include <string.h>
#include <Arduino.h>

namespace {
constexpr uint32_t PBX_MAGIC = 0x31584250;  // "PBX1"
constexpr uint8_t PBX_VERSION = 1;
const char *const MARKER_KEY = "init";
constexpr size_t PBX_PAYLOAD = PBX_CAPACITY * sizeof(PetSlot);

#pragma pack(push, 1)
struct Header {
  uint32_t magic;
  uint8_t version;
  uint8_t reserved;
  uint16_t count;
  uint32_t seq;
  uint32_t crc;  // po polach powyzej oraz po wszystkich rekordach
};
#pragma pack(pop)
static_assert(sizeof(Header) == PBX_HEADER_BYTES, "Pokebox header layout is stored in flash");

bool allZero(const void *p, size_t n) {
  const uint8_t *b = static_cast<const uint8_t *>(p);
  for (size_t i = 0; i < n; i++)
    if (b[i] != 0) return false;
  return true;
}

bool allFF(const void *p, size_t n) {
  const uint8_t *b = static_cast<const uint8_t *>(p);
  for (size_t i = 0; i < n; i++)
    if (b[i] != 0xFF) return false;
  return true;
}
}  // namespace

int16_t Pokebox::pbxDexCount() { return DEX_COUNT; }

Pokebox::GenClass Pokebox::classify(uint8_t gen, uint32_t &seqOut) {
  Header h;
  uint32_t base = gen * PBX_GEN_BYTES;
  if (!flash.read(base, &h, sizeof(h))) return G_IOERR;
  if (allFF(&h, sizeof(h))) return G_BLANK;
  if (h.magic == 0 && allZero(&h, sizeof(h))) return G_INVALIDATED;  // swiadomie uniewazniona po nieudanym zapisie
  if (h.magic != PBX_MAGIC) return G_FOREIGN;
  if (h.version != PBX_VERSION) return G_NEWER;
  if (h.count > PBX_CAPACITY) return G_CORRUPT;
  uint32_t crc = petSlotCrcUpdate(PET_SLOT_CRC_INIT, &h, offsetof(Header, crc));
  uint8_t chunk[256];
  for (size_t off = 0; off < PBX_PAYLOAD; off += sizeof(chunk)) {
    size_t n = PBX_PAYLOAD - off < sizeof(chunk) ? PBX_PAYLOAD - off : sizeof(chunk);
    if (!flash.read(base + PBX_HEADER_BYTES + off, chunk, n)) return G_IOERR;
    crc = petSlotCrcUpdate(crc, chunk, n);
  }
  if (crc != h.crc) return G_CORRUPT;
  seqOut = h.seq;
  return G_VALID;
}

void Pokebox::markInitialized() {
  if (!marker.getBool(MARKER_KEY, false)) marker.putBool(MARKER_KEY, true);
}

void Pokebox::recount() {
  used = 0;
  empties = 0;
  for (uint16_t i = 0; i < PBX_CAPACITY; i++) {
    if (petSlotEmpty(slots[i])) empties++;
    else if (petSlotValid(slots[i], DEX_COUNT)) used++;
  }
}

void Pokebox::begin() {
  memset(slots, 0, sizeof(slots));
  recount();
  seq = 0;
  winner = -1;
  if (!flash.present()) {
    st = PBX_NOPART;
    return;
  }
  uint32_t seqs[PBX_GEN_COUNT] = {};
  GenClass cls[PBX_GEN_COUNT];
  for (uint8_t g = 0; g < PBX_GEN_COUNT; g++) cls[g] = classify(g, seqs[g]);
  for (uint8_t g = 0; g < PBX_GEN_COUNT; g++) {
    // blad odczytu albo nowszy format w ktorejkolwiek generacji: nie wiemy, co jest najnowsze, wiec nie zapisujemy
    if (cls[g] == G_IOERR) {
      st = PBX_NOPART;
      Serial.printf("POKEBOX: blad odczytu flash, zapis zablokowany do restartu\n");
      return;
    }
  }
  bool anyNewer = cls[0] == G_NEWER || cls[1] == G_NEWER;
  for (uint8_t g = 0; g < PBX_GEN_COUNT; g++) {
    if (cls[g] != G_VALID) continue;
    // porownanie z zawinieciem licznika; remis zostawia nizsza generacje
    if (winner < 0 || (int32_t)(seqs[g] - seqs[winner]) > 0) winner = (int8_t)g;
  }
  if (winner >= 0) {
    if (!flash.read(winner * PBX_GEN_BYTES + PBX_HEADER_BYTES, slots, PBX_PAYLOAD)) {
      memset(slots, 0, sizeof(slots));
      recount();
      winner = -1;
      st = PBX_CORRUPT;
      return;
    }
    seq = seqs[winner];
    recount();
    for (uint16_t i = 0; i < PBX_CAPACITY; i++)
      if (occupied(i)) slots[i].nick[sizeof(slots[i].nick) - 1] = 0;
    if (anyNewer) {
      st = PBX_NEWER;  // dane v1 widoczne, ale nic nie zapisujemy: nie skasujemy nowszej generacji
      Serial.printf("POKEBOX: nowszy format, zapis zablokowany\n");
      return;
    }
    st = PBX_OK;
    markInitialized();
    return;
  }
  bool corrupt = false, foreign = false, newer = false;
  for (uint8_t g = 0; g < PBX_GEN_COUNT; g++) {
    corrupt |= cls[g] == G_CORRUPT;
    foreign |= cls[g] == G_FOREIGN;
    newer |= cls[g] == G_NEWER;
  }
  if (newer) {
    st = PBX_NEWER;
    Serial.printf("POKEBOX: nowszy format, zapis zablokowany\n");
    return;
  }
  if (!marker.getBool(MARKER_KEY, false)) {
    // nigdy nie bylo poprawnego zapisu: slady (np. przerwane pierwsze kasowanie, stare dane) to nie dane gracza
    st = PBX_BLANK;
    if (corrupt || foreign) Serial.printf("POKEBOX: smieci bez znacznika, inicjalizuje przy pierwszym zapisie\n");
    return;
  }
  st = corrupt ? PBX_CORRUPT : foreign ? PBX_FOREIGN : PBX_BLANK;
  if (st != PBX_BLANK) Serial.printf("POKEBOX stan %u: zapis zablokowany\n", (unsigned)st);
}

int16_t Pokebox::find(uint32_t uid) const {
  if (!uid) return -1;
  for (uint16_t i = 0; i < PBX_CAPACITY; i++)
    if (occupied(i) && slots[i].uid == uid) return (int16_t)i;
  return -1;
}

bool Pokebox::verifyGen(uint8_t gen, uint32_t expectSeq) {
  uint32_t got = 0;
  return classify(gen, got) == 1 && got == expectSeq;
}

// Zapis RAM do generacji, ktora nie jest teraz zwycieska. Poprzednia generacja zostaje nietknieta.
bool Pokebox::commit() {
  if (!writable()) return false;
  uint8_t target = winner == 0 ? 1 : 0;
  uint32_t newSeq = seq + 1;
  Header h;
  memset(&h, 0, sizeof(h));
  h.magic = PBX_MAGIC;
  h.version = PBX_VERSION;
  h.count = used;
  h.seq = newSeq;
  uint32_t crc = petSlotCrcUpdate(PET_SLOT_CRC_INIT, &h, offsetof(Header, crc));
  h.crc = petSlotCrcUpdate(crc, slots, PBX_PAYLOAD);
  uint32_t base = target * PBX_GEN_BYTES;
  bool headerWritten = false;
  bool ok = flash.erase(base, PBX_GEN_BYTES) && flash.write(base + PBX_HEADER_BYTES, slots, PBX_PAYLOAD);
  if (ok) {
    headerWritten = true;
    ok = flash.write(base, &h, sizeof(h)) && verifyGen(target, newSeq);  // naglowek na koncu
  }
  if (!ok) {
    // RAM wraca do poprzedniego stanu (wywolujacy), wiec generacja z nowszym seq nie moze wygrac przy starcie
    if (headerWritten) {
      uint8_t zeros[PBX_HEADER_BYTES] = {};
      flash.write(base, zeros, sizeof(zeros));  // NOR: 1->0 jest dozwolone bez kasowania
    }
    return false;
  }
  winner = (int8_t)target;
  seq = newSeq;
  st = PBX_OK;
  markInitialized();
  return true;
}

// Miejsce za ostatnim rekordem. Dziury po wyjetych zamykamy dopiero, gdy koniec jest zajety; tylko RAM.
int16_t Pokebox::append(const PetSlot &s) {
  if (!empties) return -1;
  uint16_t end = PBX_CAPACITY;
  while (end && petSlotEmpty(slots[end - 1])) end--;
  if (end == PBX_CAPACITY) {
    end = 0;
    for (uint16_t i = 0; i < PBX_CAPACITY; i++)
      if (!petSlotEmpty(slots[i])) slots[end++] = slots[i];
    memset(&slots[end], 0, (PBX_CAPACITY - end) * sizeof(PetSlot));
  }
  slots[end] = s;
  recount();
  return (int16_t)end;
}

int16_t Pokebox::add(const PetSlot &s) {
  if (!writable() || full() || !petSlotValid(s, DEX_COUNT) || find(s.uid) >= 0) return -1;
  const int16_t at = append(s);
  if (at < 0 || commit()) return at;
  memset(&slots[at], 0, sizeof(PetSlot));
  recount();
  return -1;
}

bool Pokebox::exchange(uint32_t uid, const PetSlot &incoming) {
  const int16_t at = find(uid);
  if (!writable() || at < 0 || !petSlotValid(incoming, DEX_COUNT) || find(incoming.uid) >= 0) return false;
  memset(&slots[at], 0, sizeof(PetSlot));
  recount();
  append(incoming);
  if (commit()) return true;
  begin();  // RAM znowu zgodny z flash
  return false;
}

bool Pokebox::removeUid(uint32_t uid) {
  int16_t i = find(uid);
  if (!writable() || i < 0) return false;
  PetSlot saved = slots[i];
  memset(&slots[i], 0, sizeof(PetSlot));
  recount();
  if (commit()) return true;
  slots[i] = saved;
  recount();
  return false;
}

bool Pokebox::setFavorite(uint32_t uid, bool on) {
  int16_t i = find(uid);
  if (!writable() || i < 0) return false;
  const uint8_t saved = slots[i].flags;
  slots[i].flags = on ? saved | SLOT_FLAG_FAVORITE : saved & ~SLOT_FLAG_FAVORITE;
  if (slots[i].flags == saved || commit()) return true;
  slots[i].flags = saved;
  return false;
}

uint16_t Pokebox::removeIf(bool (*pred)(uint32_t uid, void *ctx), void *ctx) {
  if (!writable()) return 0;
  uint16_t n = 0;
  for (uint16_t i = 0; i < PBX_CAPACITY; i++) {
    if (!occupied(i) || !pred(slots[i].uid, ctx)) continue;
    memset(&slots[i], 0, sizeof(PetSlot));
    n++;
  }
  if (!n) return 0;
  recount();
  if (!commit()) {
    Serial.printf("POKEBOX dedup: zapis sie nie udal, duplikaty zostaja do nastepnej proby\n");
    begin();  // RAM znowu zgodny z flash (duplikaty widoczne), kolejna akcja powtorzy dedup
    return 0;
  }
  return n;
}

bool Pokebox::replaceAll(const uint8_t *records, uint16_t n) {
  if (n > PBX_CAPACITY || st == PBX_NOPART || st == PBX_NEWER) return false;
  st = PBX_OK;  // winner = -1 po uszkodzeniu: zapis zaczyna od generacji 0
  memset(slots, 0, sizeof(slots));
  if (n) memcpy(slots, records, n * sizeof(PetSlot));
  recount();
  if (commit()) return true;
  begin();  // RAM znowu zgodny z flash
  return false;
}

bool Pokebox::format() {
  if (!flash.present() || st == PBX_NEWER) return false;
  bool ok = flash.erase(0, PBX_FLASH_BYTES);
  if (ok) marker.remove(MARKER_KEY);
  begin();  // klasyfikuje od nowa (po nieudanym kasowaniu moze zostac CORRUPT/FOREIGN)
  return ok && st == PBX_BLANK;
}
