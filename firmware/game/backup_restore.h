#pragma once
#include "backup_image.h"

// Zrzut stanu do wycofania, przygotowanie pliku do wpisania i samo wpisanie do NVS.
// Bez flash i bez decyzji: kolejnosc krokow i odpornosc na zanik zasilania sa w backup_store.
namespace backup_image {

// Stan gry bajt w bajt, bez ocen: usterka obecnego zapisu nie moze zablokowac przywracania.
// Wywolujacy najpierw robi Pet::persist(). Uszkodzony Pokebox dostaje KIND_BOX_RAW zamiast sekcji.
// 0 = nie zmiescilo sie albo Pokeboksu nie wolno ruszac (NOPART, NEWER).
size_t snapshot(Preferences &nvs, const Pokebox &box, const char *fw, uint32_t created, uint8_t *out, size_t capacity);

struct PrepareReport {
  size_t bytes = 0;
  bool boxKept = false;    // kopia bez Pokeboksu: zostaje obecny
  uint16_t displaced = 0;  // stworki aktywne albo z druzyny, ktore przeniosa sie wtedy do Pokeboksu
};
enum Prepare : uint8_t {
  PREP_OK,
  PREP_BOX_FULL,    // kopia bez Pokeboksu, a na obecne stworki nie ma miejsca
  PREP_BOX_LOCKED,  // kopia bez Pokeboksu, a obecny jest uszkodzony
  PREP_FAILED,
};

// Z poprawnego pliku robi obraz gotowy do wpisania: wartosci przyciete do zakresow gry, wyprawa nie dluzsza
// niz od teraz, komplet Pokeboksu. active = obecny aktywny stworek, nullptr = jajko.
Prepare prepare(const Info &file, const PetSlot *active, const PetTeam &team, const Pokebox &box, uint32_t now,
                uint8_t *out, size_t capacity, PrepareReport &report);

// Wpisuje klucze i druzyne z obrazu, usuwa klucze, ktorych w nim nie ma, i sprawdza kazdy odczytem.
// Mozna powtarzac od poczatku dowolnie wiele razy. false = blad zapisu.
bool applyKeys(Preferences &nvs, const Info &image);

PetSlot sanitized(PetSlot s);  // parametry w zakresach gry, imie zakonczone zerem

}  // namespace backup_image
