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
  return s.version == PET_SLOT_VERSION && s.speciesId >= 1 && s.speciesId <= DEX_COUNT && s.uid != 0;
}

uint32_t journalCrc(const Journal &j) { return petSlotCrc(&j, offsetof(Journal, crc)); }
}  // namespace

void PetTeam::loadSlot(uint8_t i) {
  memset(&slots[i], 0, sizeof(PetSlot));
  Preferences &prefs = pet.storage();
  if (!prefs.isKey(SLOT_KEYS[i])) return;
  StoredSlot stored;
  if (prefs.getBytesLength(SLOT_KEYS[i]) != sizeof(stored)) {
    Serial.printf("TEAM slot %u: zly rozmiar, pomijam\n", (unsigned)i);
    return;
  }
  prefs.getBytes(SLOT_KEYS[i], &stored, sizeof(stored));
  if (stored.crc != petSlotCrc(&stored.slot, sizeof(stored.slot)) || !slotValid(stored.slot)) {
    Serial.printf("TEAM slot %u: uszkodzony, pomijam\n", (unsigned)i);
    return;
  }
  slots[i] = stored.slot;
  slots[i].nick[sizeof(slots[i].nick) - 1] = 0;
}

bool PetTeam::writeSlot(uint8_t i, const PetSlot &s) {
  if (i >= TEAM_SIZE) return false;
  Preferences &prefs = pet.storage();
  if (petSlotEmpty(s)) {
    prefs.remove(SLOT_KEYS[i]);
    memset(&slots[i], 0, sizeof(PetSlot));
    return true;
  }
  StoredSlot stored;
  stored.slot = s;
  stored.crc = petSlotCrc(&stored.slot, sizeof(stored.slot));
  prefs.putBytes(SLOT_KEYS[i], &stored, sizeof(stored));
  slots[i] = s;
  return true;
}

void PetTeam::begin() {
  for (uint8_t i = 0; i < TEAM_SIZE; i++) loadSlot(i);
  recoverJournal();
}

bool PetTeam::journalPending() const { return pet.storage().isKey(JOURNAL_KEY); }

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
// Wszystkie sa idempotentne, wiec recoverJournal() moze je powtorzyc od poczatku.
void PetTeam::finishSwap(uint8_t i, const PetSlot &active, const PetSlot &picked) {
  writeSlot(i, active);
  pet.restore(picked);  // konczy sie Pet::save(), ktory zapisuje uid jako ostatni
  pet.storage().remove(JOURNAL_KEY);
}

bool PetTeam::swapWith(uint8_t i, bool externalBusy) {
  if (swapBlock(i, externalBusy) != SWAP_OK) return false;
  Journal j;
  memset(&j, 0, sizeof(j));
  j.version = PET_SLOT_VERSION;
  j.index = i;
  j.active = pet.snapshot();
  j.picked = slots[i];
  if (!slotValid(j.active) || !slotValid(j.picked)) return false;
  j.crc = journalCrc(j);
  pet.storage().putBytes(JOURNAL_KEY, &j, sizeof(j));  // od tej chwili A i P sa bezpieczne
  finishSwap(i, j.active, j.picked);
  return true;
}

void PetTeam::recoverJournal() {
  Preferences &prefs = pet.storage();
  if (!prefs.isKey(JOURNAL_KEY)) return;
  Journal j;
  if (prefs.getBytesLength(JOURNAL_KEY) != sizeof(j)) {
    prefs.remove(JOURNAL_KEY);  // nie zdazyl sie zapisac w calosci: nic sie nie zmienilo
    return;
  }
  prefs.getBytes(JOURNAL_KEY, &j, sizeof(j));
  if (j.version != PET_SLOT_VERSION || j.index >= TEAM_SIZE || j.crc != journalCrc(j) ||
      !slotValid(j.active) || !slotValid(j.picked)) {
    prefs.remove(JOURNAL_KEY);
    return;
  }
  if (pet.uid == j.picked.uid) {
    // krok 3 sie skonczyl (uid to ostatni zapis w Pet::save()); wystarczy domknac dziennik
    writeSlot(j.index, j.active);
    prefs.remove(JOURNAL_KEY);
  } else if (pet.uid == j.active.uid) {
    finishSwap(j.index, j.active, j.picked);
  } else {
    // nieznany stan: nie ruszamy aktywnego, dziennik zostaje (trzyma obu stworkow) i blokuje wymiany
    Serial.printf("TEAM dziennik wymiany: aktywny nie pasuje, zostawiam\n");
  }
}

bool PetTeam::put(uint8_t i, const PetSlot &s) {
  if (i >= TEAM_SIZE || occupied(i) || !slotValid(s) || journalPending()) return false;
  return writeSlot(i, s);
}

bool PetTeam::release(uint8_t i) {
  if (!occupied(i) || journalPending()) return false;
  return writeSlot(i, PetSlot{});
}
