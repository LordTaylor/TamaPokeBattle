#pragma once
#include <Preferences.h>
#include "pet_slot.h"
#include "pokebox_flash.h"

// Pokebox: magazyn PBX_CAPACITY osobnikow (PetSlot) w surowym flash, dwie generacje A/B.
// Generacja = naglowek + rekordy; naglowek zapisywany NA KONCU, wiec poprawny naglowek oznacza
// kompletna generacje. Wygrywa poprawna generacja o wiekszym numerze sekwencji (remis: nizsza).
// Rekordy niepoprawne (np. po downgrade) zostaja w obrazie bajt w bajt i sa przepisywane bez zmian.
// Nowy osobnik trafia zawsze za ostatniego, wiec kolejnosc rekordow to kolejnosc zdobycia.
constexpr uint16_t PBX_CAPACITY = 400;
constexpr uint32_t PBX_SECTOR = 4096;
constexpr uint32_t PBX_HEADER_BYTES = 16;
constexpr uint32_t PBX_GEN_BYTES = 4 * PBX_SECTOR;
constexpr uint8_t PBX_GEN_COUNT = 2;
constexpr uint32_t PBX_FLASH_BYTES = PBX_GEN_COUNT * PBX_GEN_BYTES;
static_assert(PBX_HEADER_BYTES + PBX_CAPACITY * sizeof(PetSlot) <= PBX_GEN_BYTES, "Pokebox generation must fit its sectors");

enum PokeboxState : uint8_t {
  PBX_OK,       // poprawna generacja wczytana
  PBX_BLANK,    // nigdy nie zapisany (brak znacznika w NVS) albo czysty: pusty Pokebox, zapis dozwolony
  PBX_CORRUPT,  // znacznik mowi, ze Pokebox byl zapisany, a zadna generacja nie jest poprawna: zapis zablokowany
  PBX_FOREIGN,  // jw., ale obszar zawiera cudze dane: zapis zablokowany
  PBX_NOPART,   // brak partycji / flash: zapis zablokowany
  PBX_NEWER,    // nasz naglowek w nieznanej wersji (nowszy firmware): zawsze zablokowany, nigdy nie formatujemy
};

class Pokebox {
public:
  // marker: osobna przestrzen NVS; klucz "init" mowi, ze Pokebox mial juz poprawna generacje.
  // Bez markera slady po przerwanym pierwszym zapisie albo stare dane w ffat nie blokuja Pokeboksu na stale.
  Pokebox(PokeboxFlash &flash, Preferences &marker) : flash(flash), marker(marker) {}

  void begin();  // wczytuje; nie zapisuje niczego poza znacznikiem
  PokeboxState state() const { return st; }
  bool writable() const { return st == PBX_OK || st == PBX_BLANK; }

  uint16_t count() const { return used; }                      // poprawne osobniki
  bool full() const { return empties == 0; }
  const PetSlot &at(uint16_t i) const { return slots[i < PBX_CAPACITY ? i : 0]; }
  bool occupied(uint16_t i) const { return i < PBX_CAPACITY && petSlotValid(slots[i], pbxDexCount()); }
  int16_t find(uint32_t uid) const;  // -1 = brak

  // Zapis trwaly (zapis generacji + weryfikacja) albo false i stan bez zmian.
  int16_t add(const PetSlot &s);  // indeks albo -1
  bool removeUid(uint32_t uid);
  bool exchange(uint32_t uid, const PetSlot &incoming);  // jednym zapisem: uid znika, incoming trafia na koniec
  bool setFavorite(uint32_t uid, bool on);

  // Usuwa rekordy, dla ktorych pred() zwroci true, jednym zapisem. Zwraca liczbe usunietych;
  // przy bledzie zapisu RAM zostaje bez duplikatow, a flash je zachowuje (powtorka przy nastepnym starcie).
  uint16_t removeIf(bool (*pred)(uint32_t uid, void *ctx), void *ctx);

  // Cala zawartosc jednym zapisem A/B (przywracanie kopii). records: niewyrownane PetSlot.
  // Zastepuje takze CORRUPT/FOREIGN, wiec wywolujacy musi wczesniej zabezpieczyc surowe bajty.
  bool replaceAll(const uint8_t *records, uint16_t n);

  // Jawne wyczyszczenie (komenda WIPE): formatuje takze CORRUPT/FOREIGN, nigdy NEWER.
  bool format();

  static int16_t pbxDexCount();

private:
  PokeboxFlash &flash;
  Preferences &marker;
  PokeboxState st = PBX_NOPART;
  PetSlot slots[PBX_CAPACITY];
  uint16_t used = 0;
  uint16_t empties = PBX_CAPACITY;
  uint32_t seq = 0;
  int8_t winner = -1;  // generacja z aktualnymi danymi, -1 = brak

  enum GenClass : int8_t { G_VALID = 1, G_BLANK = 0, G_CORRUPT = -1, G_FOREIGN = -2, G_NEWER = -3, G_IOERR = -4, G_INVALIDATED = 2 };
  GenClass classify(uint8_t gen, uint32_t &seqOut);
  bool verifyGen(uint8_t gen, uint32_t expectSeq);
  bool commit();
  void recount();
  int16_t append(const PetSlot &s);
  void markInitialized();
};
