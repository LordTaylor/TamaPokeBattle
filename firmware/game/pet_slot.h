#pragma once
#include <stdint.h>
#include "hat_id.h"
#include <string.h>

// Zapisywalny zrzut jednego osobnika (stworek w pokebolu). Zawiera tylko pola,
// ktore aktywny stworek tez trzyma w NVS: reszta (liczniki zaniedbania, odroczenia,
// animacje) jest zerowana przy Pet::restore().
constexpr uint8_t TEAM_SIZE = 5;          // pokeboli poza aktywnym stworkiem
constexpr uint8_t PET_SLOT_VERSION = 1;
constexpr uint8_t PET_SLOT_NICK_BYTES = 12;

// wartosci swiezego osobnika: jedno zrodlo dla newEgg() i makeFreshSlot()
constexpr uint8_t PET_FRESH_FULLNESS = 80;
constexpr uint8_t PET_FRESH_JOY = 80;
constexpr uint8_t PET_FRESH_ENERGY = 80;
constexpr uint8_t PET_FRESH_HYGIENE = 100;

enum : uint8_t {
  SLOT_FLAG_SHINY = 1 << 0,
  SLOT_FLAG_BERRY_KNOWN = 1 << 1,
  SLOT_FLAG_CAUGHT = 1 << 2,  // zlapany, nie wyklocony: nie wpisuje sie do dexu "criados"
  SLOT_FLAG_HAT = 1 << 3,  // legacy straw hat
  SLOT_HAT_MASK = 7 << 3,  // bits 3..5, no size change
  SLOT_FLAG_FAVORITE = 1 << 6,  // chroniony: bez wypuszczania i wymiany (Trade odrzuca bity 6-7)
  SLOT_FLAG_KEEP_FORM = 1 << 7,  // gracz odmowil ewolucji: tylko maly przycisk EVO (Trade zdejmuje bit)
};

static_assert(HAT_COUNT <= 8, "Slot reserves three bits per hat");

#pragma pack(push, 1)
struct PetSlot {
  uint8_t version;
  uint32_t uid;        // identyfikator osobnika, 0 = brak
  int16_t speciesId;   // 0 = pusty slot
  uint8_t flags;
  uint32_t ageMinutes;
  uint8_t fullness, joy, energy, hygiene, poops, weight;
  uint8_t geneAtk, geneDef, geneSpe, trAtk, trDef, trSpe;
  uint8_t careMistakes, bond;
  uint16_t medals;
  char nick[PET_SLOT_NICK_BYTES];
};
#pragma pack(pop)
static_assert(sizeof(PetSlot) == 40, "PetSlot layout is stored in NVS: bump PET_SLOT_VERSION when it changes");

inline bool petSlotEmpty(const PetSlot &s) { return s.speciesId <= 0; }

// Slot nadajacy sie do zapisu/odczytu: jedna regula dla druzyny i Pokeboksu
inline bool petSlotValid(const PetSlot &s, int16_t dexCount) {
  return s.version == PET_SLOT_VERSION && s.speciesId >= 1 && s.speciesId <= dexCount && s.uid != 0;
}

// FNV-1a po bajtach; petSlotCrcUpdate() pozwala liczyc CRC kawalkami (start: PET_SLOT_CRC_INIT)
constexpr uint32_t PET_SLOT_CRC_INIT = 2166136261UL;
inline uint32_t petSlotCrcUpdate(uint32_t v, const void *data, size_t len) {
  const uint8_t *p = static_cast<const uint8_t *>(data);
  for (size_t i = 0; i < len; i++) v = (v ^ p[i]) * 16777619UL;
  return v;
}
inline uint32_t petSlotCrc(const void *data, size_t len) {
  return petSlotCrcUpdate(PET_SLOT_CRC_INIT, data, len);
}

// Swiezy osobnik poziomu 1 (zlapany stworek). Rzuty genow (0..20) i uid wstrzykiwane.
inline PetSlot makeFreshSlot(int16_t speciesId, bool shiny, bool caught, uint32_t uid,
                             uint8_t geneRollAtk, uint8_t geneRollDef, uint8_t geneRollSpe) {
  PetSlot s;
  memset(&s, 0, sizeof(s));
  s.version = PET_SLOT_VERSION;
  s.uid = uid;
  s.speciesId = speciesId;
  s.flags = (shiny ? SLOT_FLAG_SHINY : 0) | (caught ? SLOT_FLAG_CAUGHT : 0);
  s.fullness = PET_FRESH_FULLNESS;
  s.joy = PET_FRESH_JOY;
  s.energy = PET_FRESH_ENERGY;
  s.hygiene = PET_FRESH_HYGIENE;
  s.geneAtk = 90 + (geneRollAtk % 21);
  s.geneDef = 90 + (geneRollDef % 21);
  s.geneSpe = 90 + (geneRollSpe % 21);
  return s;
}

// Powody, dla ktorych nie mozna teraz zamienic aktywnego stworka (toast w UI).
enum SwapBlock : uint8_t {
  SWAP_OK = 0,
  SWAP_EGG,
  SWAP_CEREMONY,
  SWAP_EVOLVING,
  SWAP_EXPEDITION,
  SWAP_SLEEPING,
  SWAP_PVP,
  SWAP_BUSY,        // modal, walka z dzikim, ekran lapania: ustawia wywolujacy
  SWAP_EMPTY_SLOT,
  SWAP_JOURNAL,     // niedokonczona wymiana w dzienniku
};
