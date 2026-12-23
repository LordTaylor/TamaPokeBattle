#include "pokebox_view.h"
#include <algorithm>
#include <string.h>

namespace pokebox_view {

bool matches(const PetSlot &s, uint8_t filter) {
  switch (filter) {
    case FILTER_ALL: return true;
    case FILTER_FAVORITE: return s.flags & SLOT_FLAG_FAVORITE;
    case FILTER_SHINY: return s.flags & SLOT_FLAG_SHINY;
    default: return filter < FILTER_COUNT && inRegion(s.speciesId, filter - FILTER_REGION + 1);
  }
}

uint16_t build(const Pokebox &box, uint8_t filter, Sort sort, NameOf nameOf, uint16_t *out) {
  uint16_t n = 0;
  for (uint16_t i = 0; i < PBX_CAPACITY; i++)
    if (box.occupied(i) && matches(box.at(i), filter)) out[n++] = i;
  std::sort(out, out + n, [&](uint16_t left, uint16_t right) {
    const PetSlot &a = box.at(left), &b = box.at(right);
    if (sort == SORT_RECENT) return left > right;
    if (sort == SORT_LEVEL && a.ageMinutes != b.ageMinutes) return a.ageMinutes > b.ageMinutes;
    if (sort == SORT_NAME) {
      const int order = strcmp(nameOf(a), nameOf(b));
      if (order) return order < 0;
    }
    if (eastPet(a.speciesId) || eastPet(b.speciesId)) {
      if (a.speciesId != b.speciesId) return a.speciesId < b.speciesId;
    } else if (a.speciesId != b.speciesId) return NATIONAL_ID[a.speciesId] < NATIONAL_ID[b.speciesId];
    return a.uid < b.uid;
  });
  return n;
}

uint8_t nextFilter(const Pokebox &box, uint8_t current) {
  for (uint8_t f = current + 1; f < FILTER_COUNT; f++)
    for (uint16_t i = 0; i < PBX_CAPACITY; i++)
      if (box.occupied(i) && matches(box.at(i), f)) return f;
  return FILTER_ALL;
}

}  // namespace pokebox_view
