#include "pet_team.h"
#include <stddef.h>

namespace {
const char *const SLOT_KEYS[TEAM_SIZE] = { "team0", "team1", "team2", "team3", "team4" };
const char *const JOURNAL_KEY = "teamsw";

#pragma pack(push, 1)
struct StoredSlot {
  PetSlot slot;
  uint32_t crc;  // po polu slot
};
struct Journal {
  uint8_t version;
  uint8_t index;
  PetSlot active;  // A: aktywny sprzed wymiany
  PetSlot picked;  // P: stworek ze slotu index
  uint32_t crc;    // po wszystkim przed nim
};
#pragma pack(pop)

bool slotValid(const PetSlot &s) {
  return petSlotValid(s, PET_COUNT);
}

uint32_t journalCrc(const Journal &j) { return petSlotCrc(&j, offsetof(Journal, crc)); }
}  // namespace

const char *PetTeam::storedKey(uint8_t i) { return SLOT_KEYS[i]; }

PetTeam::Stored PetTeam::readStored(Preferences &prefs, uint8_t i, PetSlot &s) {
  memset(&s, 0, sizeof(s));
  if (!prefs.isKey(SLOT_KEYS[i])) return SLOT_ABSENT;
  StoredSlot stored;
  if (prefs.getBytesLength(SLOT_KEYS[i]) != sizeof(stored)) return SLOT_BAD_SIZE;
  if (prefs.getBytes(SLOT_KEYS[i], &stored, sizeof(stored)) != sizeof(stored) ||
      stored.crc != petSlotCrc(&stored.slot, sizeof(stored.slot)) || !slotValid(stored.slot)) return SLOT_DAMAGED;
  s = stored.slot;
  return SLOT_READ;
}

bool PetTeam::writeStored(Preferences &prefs, uint8_t i, const PetSlot &s) {
  StoredSlot stored;
  stored.slot = s;
  stored.crc = petSlotCrc(&stored.slot, sizeof(stored.slot));
  return prefs.putBytes(SLOT_KEYS[i], &stored, sizeof(stored)) == sizeof(stored);
}

bool PetTeam::clearStored(Preferences &prefs, uint8_t i) {
  if (prefs.isKey(SLOT_KEYS[i])) prefs.remove(SLOT_KEYS[i]);
  return !prefs.isKey(SLOT_KEYS[i]);
}

void PetTeam::loadSlot(uint8_t i) {
  const Stored r = readStored(store(), i, slots[i]);
  slots[i].nick[sizeof(slots[i].nick) - 1] = 0;
  if (r == SLOT_BAD_SIZE) Serial.printf("TEAM slot %u: zly rozmiar, pomijam\n", (unsigned)i);
  if (r == SLOT_DAMAGED) Serial.printf("TEAM slot %u: uszkodzony, pomijam\n", (unsigned)i);
}

bool PetTeam::writeSlot(uint8_t i, const PetSlot &s) {
  if (i >= TEAM_SIZE) return false;
  Preferences &prefs = store();
  if (petSlotEmpty(s)) {
    if (prefs.isKey(SLOT_KEYS[i]) && !prefs.remove(SLOT_KEYS[i])) return false;
    memset(&slots[i], 0, sizeof(PetSlot));
    return true;
  }
  if (!writeStored(prefs, i, s)) return false;
  slots[i] = s;
  return true;
}

void PetTeam::begin() {
  for (uint8_t i = 0; i < TEAM_SIZE; i++) loadSlot(i);
  recoverJournal();
}

bool PetTeam::journalPending() const { return store().isKey(JOURNAL_KEY) || store().isKey("trade"); }

uint8_t PetTeam::count() const {
  uint8_t n = 0;
  for (uint8_t i = 0; i < TEAM_SIZE; i++) n += occupied(i) ? 1 : 0;
  return n;
}

int8_t PetTeam::firstFree() const {
  for (uint8_t i = 0; i < TEAM_SIZE; i++)
    if (!occupied(i)) return (int8_t)i;
  return -1;
}

bool PetTeam::hasUid(uint32_t uid) const {
  if (!uid) return false;
  for (uint8_t i = 0; i < TEAM_SIZE; i++)
    if (occupied(i) && slots[i].uid == uid) return true;
  return false;
}

SwapBlock PetTeam::swapBlock(uint8_t i, bool externalBusy) const {
  if (i >= TEAM_SIZE || !occupied(i)) return SWAP_EMPTY_SLOT;
  if (journalPending()) return SWAP_JOURNAL;
  SwapBlock own = pet.swapBlock();
  if (own != SWAP_OK) return own;
  return externalBusy ? SWAP_BUSY : SWAP_OK;
}

// Kroki dziennika po jego zapisie: team{i} = A, aktywny = P (z Pet::save()), usuniecie dziennika.
// Wszystkie sa idempotentne, wiec recoverJournal() moze je powtorzyc od poczatku. Blad zapisu
// przerywa bez kasowania dziennika: oba stworki zostaja w nim bezpieczne do nastepnego startu.
bool PetTeam::finishSwap(uint8_t i, const PetSlot &active, const PetSlot &picked) {
  if (!writeSlot(i, active)) return false;
  if (!pet.restore(picked)) return false;  // konczy sie Pet::save(), ktory zapisuje uid jako ostatni
  store().remove(JOURNAL_KEY);
  return true;
}

bool PetTeam::swapWith(uint8_t i, bool externalBusy) {
  if (swapBlock(i, externalBusy) != SWAP_OK) return false;
  Journal j;
  memset(&j, 0, sizeof(j));
  j.version = PET_SLOT_VERSION;
  j.index = i;
  j.active = pet.snapshot();
  j.picked = slots[i];
  j.picked.energy = j.active.energy;  // wspolna energia: zamiana stworka nie omija odpoczynku
  if (!slotValid(j.active) || !slotValid(j.picked) || j.active.uid == j.picked.uid) return false;
  j.crc = journalCrc(j);
  // bez zapisanego dziennika nie ruszamy niczego: nic sie nie zmienia, gdy NVS jest pelne
  if (store().putBytes(JOURNAL_KEY, &j, sizeof(j)) != sizeof(j)) return false;
  return finishSwap(i, j.active, j.picked);
}

// Nieznany stan (aktywny to ani A, ani P): dziennik przetrwal, a potem aktywny sie zmienil
// (np. nowe jajko po nieudanym remove, albo import backupu). Aktywny zostaje, A i P trafiaja do
// wolnych slotow (pomijamy tych, ktorzy juz tam sa), potem dziennik znika. Najgorszy wynik to klon.
void PetTeam::resolveUnknownState(uint8_t index, const PetSlot &active, const PetSlot &picked) {
  const PetSlot *both[2] = { &active, &picked };
  for (const PetSlot *s : both) {
    if (s->uid == pet.uid || hasUid(s->uid)) continue;
    int8_t target = -1;
    if (!occupied(index)) target = (int8_t)index;
    else target = firstFree();
    if (target < 0 || !writeSlot((uint8_t)target, *s)) {
      Serial.printf("TEAM dziennik: brak miejsca na stworka, zostawiam dziennik\n");
      return;  // dziennik trzyma stworka, wymiany zablokowane do zwolnienia slotu
    }
  }
  store().remove(JOURNAL_KEY);
}

void PetTeam::recoverJournal() {
  Preferences &prefs = store();
  if (!prefs.isKey(JOURNAL_KEY)) return;
  Journal j;
  if (prefs.getBytesLength(JOURNAL_KEY) != sizeof(j)) {
    // inna wersja firmware (downgrade/upgrade): nie wiemy, co jest w srodku, wiec nie kasujemy
    Serial.printf("TEAM dziennik wymiany: nieznany rozmiar, zostawiam\n");
    return;
  }
  prefs.getBytes(JOURNAL_KEY, &j, sizeof(j));
  if (j.version != PET_SLOT_VERSION) {
    Serial.printf("TEAM dziennik wymiany: nieznana wersja, zostawiam\n");
    return;
  }
  if (j.index >= TEAM_SIZE || j.crc != journalCrc(j) || !slotValid(j.active) || !slotValid(j.picked)) {
    Serial.printf("TEAM dziennik wymiany: uszkodzony, usuwam\n");
    prefs.remove(JOURNAL_KEY);
    return;
  }
  if (pet.uid == j.picked.uid) {
    // krok 3 sie skonczyl (uid to ostatni zapis w Pet::save()); wystarczy domknac dziennik
    if (writeSlot(j.index, j.active)) prefs.remove(JOURNAL_KEY);
  } else if (pet.uid == j.active.uid) {
    finishSwap(j.index, j.active, j.picked);
  } else {
    resolveUnknownState(j.index, j.active, j.picked);
  }
}

bool PetTeam::put(uint8_t i, const PetSlot &s) {
  if (i >= TEAM_SIZE || occupied(i) || !slotValid(s) || journalPending()) return false;
  if (s.uid == pet.uid || hasUid(s.uid)) return false;  // ten sam osobnik juz jest w druzynie lub aktywny
  return writeSlot(i, s);
}

bool PetTeam::setFavorite(uint8_t i, bool on) {
  if (!occupied(i) || journalPending()) return false;
  PetSlot s = slots[i];
  s.flags = on ? s.flags | SLOT_FLAG_FAVORITE : s.flags & ~SLOT_FLAG_FAVORITE;
  return writeSlot(i, s);
}

bool PetTeam::release(uint8_t i) { return !favorite(i) && clearSlot(i); }

bool PetTeam::clearSlot(uint8_t i) {
  if (!occupied(i) || journalPending()) return false;
  return writeSlot(i, PetSlot{});
}
