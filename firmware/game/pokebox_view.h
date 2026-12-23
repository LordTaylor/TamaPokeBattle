#pragma once
#include "pokebox.h"
#include "regions.h"

// Widok Pokeboksu: posortowane indeksy rekordow w RAM. Nigdy nie zmienia zapisu.
namespace pokebox_view {

enum Sort : uint8_t { SORT_NUMBER, SORT_LEVEL, SORT_NAME, SORT_RECENT, SORT_COUNT };

// 0 = wszystkie, 1 = ulubione, 2 = shiny, dalej kolejne krainy
constexpr uint8_t FILTER_ALL = 0, FILTER_FAVORITE = 1, FILTER_SHINY = 2, FILTER_REGION = 3;
constexpr uint8_t FILTER_COUNT = FILTER_REGION + REGION_COUNT;

using NameOf = const char *(*)(const PetSlot &);

bool matches(const PetSlot &s, uint8_t filter);

// Zapisuje indeksy do out (PBX_CAPACITY pozycji) i zwraca ich liczbe. Remisy: numer, potem uid.
uint16_t build(const Pokebox &box, uint8_t filter, Sort sort, NameOf nameOf, uint16_t *out);

// Nastepny filtr, ktory cos pokazuje; po ostatnim wraca do FILTER_ALL.
uint8_t nextFilter(const Pokebox &box, uint8_t current);

}  // namespace pokebox_view
