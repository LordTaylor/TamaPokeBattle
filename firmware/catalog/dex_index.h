#pragma once
#include "regions.h"

enum DexFilter : uint8_t { DEXF_ALL, DEXF_RAISED, DEXF_CAUGHT, DEXF_SHINY, DEXF_MISSING, DEXF_COUNT };

// Lista widocznych gatunkow Pokedexu. Jeden przebieg po katalogu na odswiezenie; rysowanie i dotyk
// czytaja te sama liste, wiec dotkniecie zawsze trafia w to, co widac na ekranie.
class DexIndex {
public:
  static constexpr uint8_t PAGE_SIZE = 16;

  // Collection: isRegistered / isCaught / isShinyRegistered (int16_t dex), np. Pet
  template <class Collection>
  void build(const Collection &pet, uint8_t region, DexFilter filter) {
    count_ = known_ = total_ = 0;
    for (int16_t dex = 1; dex <= PET_COUNT; dex++) {
      if (!inRegion(dex, region)) continue;
      const bool raised = pet.isRegistered(dex), caught = pet.isCaught(dex);
      total_++;
      if (raised || caught) known_++;
      const bool visible = filter == DEXF_RAISED    ? raised
                           : filter == DEXF_CAUGHT  ? caught
                           : filter == DEXF_SHINY   ? pet.isShinyRegistered(dex)
                           : filter == DEXF_MISSING ? !(raised || caught)
                                                    : true;
      if (visible) ids_[count_++] = dex;
    }
  }

  uint16_t count() const { return count_; }
  uint16_t known() const { return known_; }  // odkryte w krainie, niezaleznie od filtra
  uint16_t total() const { return total_; }  // wszystkie w krainie
  int pages() const { return count_ ? (count_ + PAGE_SIZE - 1) / PAGE_SIZE : 1; }
  int16_t at(int index) const { return index >= 0 && index < count_ ? ids_[index] : 0; }  // 0 = brak

private:
  int16_t ids_[PET_COUNT];
  uint16_t count_ = 0, known_ = 0, total_ = 0;
};
