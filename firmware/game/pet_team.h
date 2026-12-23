#pragma once
#include "pet.h"
#include "pet_slot.h"

// Druzyna: TEAM_SIZE pokeboli obok aktywnego stworka. Sloty leza w NVS (team0..team4),
// wymiana z aktywnym idzie przez dziennik "teamsw", ktory trzyma OBU stworkow naraz,
// wiec zanik zasilania w dowolnym punkcie nie gubi ani nie dubluje nikogo.
class PetTeam {
  friend class Trade;
public:
  explicit PetTeam(Pet &pet) : pet(pet) {}

  void begin();  // wczytuje sloty i konczy ewentualnie przerwana wymiane

  const PetSlot &slot(uint8_t i) const { return slots[i < TEAM_SIZE ? i : 0]; }
  bool occupied(uint8_t i) const { return i < TEAM_SIZE && !petSlotEmpty(slots[i]); }
  uint8_t count() const;
  int8_t firstFree() const;  // -1 = brak wolnego slotu
  bool hasUid(uint32_t uid) const;
  bool journalPending() const;
  uint32_t activeUid() const { return pet.uid; }

  // externalBusy: wywolujacy (UI) zglasza PvP poza walka, modale, walke z dzikim
  SwapBlock swapBlock(uint8_t i, bool externalBusy) const;
  bool swapWith(uint8_t i, bool externalBusy = false);

  bool put(uint8_t i, const PetSlot &s);  // tylko do pustego slotu (zlapany stworek)
  bool favorite(uint8_t i) const { return occupied(i) && (slots[i].flags & SLOT_FLAG_FAVORITE); }
  bool setFavorite(uint8_t i, bool on);
  bool release(uint8_t i);                // wypuszczenie przez gracza, bez nagrody; ulubiony odmawia
  bool clearSlot(uint8_t i);              // oproznienie po przeniesieniu stworka gdzie indziej

  // Slot w NVS razem z suma kontrolna. Statyczne, bo przywracanie kopii pracuje przed wczytaniem gry.
  enum Stored : uint8_t { SLOT_ABSENT, SLOT_READ, SLOT_BAD_SIZE, SLOT_DAMAGED };
  static const char *storedKey(uint8_t i);
  static Stored readStored(Preferences &prefs, uint8_t i, PetSlot &s);  // poza SLOT_READ slot jest wyzerowany
  static bool writeStored(Preferences &prefs, uint8_t i, const PetSlot &s);
  static bool clearStored(Preferences &prefs, uint8_t i);

private:
  Pet &pet;
  PetSlot slots[TEAM_SIZE] = {};

  Preferences &store() const { return pet.prefs; }
  bool writeSlot(uint8_t i, const PetSlot &s);  // false = zapis do NVS sie nie udal
  void loadSlot(uint8_t i);
  bool finishSwap(uint8_t i, const PetSlot &active, const PetSlot &picked);
  void recoverJournal();
  void resolveUnknownState(uint8_t index, const PetSlot &active, const PetSlot &picked);
};
