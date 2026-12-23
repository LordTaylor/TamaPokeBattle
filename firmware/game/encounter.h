#pragma once
#include <stdint.h>
#include "regions.h"

// Dobor gatunku dla spaceru, spotkania i jajka z inkubatora. Czysta logika: rzuty podaje wywolujacy.
namespace encounter {

enum Weather : uint8_t { CLEAR, SUN, RAIN, WIND, WEATHER_COUNT };

// Pogoda w grze: stala przez szesc godzin w danej krainie, bez GPS i internetu.
Weather weatherAt(uint32_t epoch, uint8_t region);
bool weatherLikes(Weather w, uint8_t type1, uint8_t type2);

// Gatunek nalezy do krainy takze wtedy, gdy ewoluuje w kogos z niej albo jest jej starterem:
// Hisui ma same formy koncowe, wiec bez tego nie mialoby zadnego spotkania.
struct Habitat {
  explicit Habitat(uint8_t region);
  // Evolution rules also contain companions that have no wild habitat.
  bool has(int16_t dex) const {
    return dex >= 1 && dex <= DEX_COUNT && (bits[dex >> 3] & (1 << (dex & 7)));
  }

 private:
  void mark(int16_t dex) {
    if (dex >= 1 && dex <= DEX_COUNT) bits[dex >> 3] |= (uint8_t)(1 << (dex & 7));
  }
  uint8_t bits[DEX_COUNT / 8 + 1] = {};
};

struct Context {
  uint8_t region = 0;   // 0 = wszystkie krainy: spotkania dokladnie jak przed podrozami
  uint8_t phase = 1;    // pora dnia
  Weather weather = CLEAR;
  int16_t chain = 0;    // gatunek serii, 0 = brak
};

// Zwraca zawsze gatunek, ktory da sie zlapac. Kolejnosc luzowania: rzadkosc, potem kraina.
int16_t pick(const Context &c, uint32_t speciesRoll, uint8_t rarityRoll, uint8_t chainRoll);

// Trzy przykladowe gatunki krainy na ekran podrozy
void samples(uint8_t region, int16_t (&out)[3]);

// Jajko: im dluzszy spacer, tym wieksza szansa na rzadki gatunek. tier 0..2
int16_t pickEgg(uint8_t region, uint8_t tier, uint32_t speciesRoll, uint8_t rarityRoll);

}  // namespace encounter
