#include "dex_index.h"
#include <cstdio>
#include <set>

static int failures = 0;
#define CHECK(expr) do { if (!(expr)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #expr); failures++; } } while (0)

struct FakeCollection {
  std::set<int> raised, caught, shiny;
  bool isRegistered(int16_t d) const { return raised.count(d); }
  bool isCaught(int16_t d) const { return caught.count(d); }
  bool isShinyRegistered(int16_t d) const { return shiny.count(d); }
};

int main() {
  static DexIndex index;
  CHECK(index.count() == 0 && index.pages() == 1 && index.at(0) == 0);

  FakeCollection pet;
  index.build(pet, 0, DEXF_ALL);
  CHECK(index.count() == PET_COUNT && index.total() == PET_COUNT && index.known() == 0);
  CHECK(index.pages() == (PET_COUNT + 15) / 16);
  CHECK(index.at(0) == 1 && index.at(PET_COUNT - 1) == PET_COUNT);
  CHECK(index.at(PET_COUNT) == 0 && index.at(-1) == 0);

  index.build(pet, 0, DEXF_CAUGHT);
  CHECK(index.count() == 0 && index.pages() == 1 && index.at(0) == 0);

  pet.raised = {1, 4};
  pet.caught = {4, 7, 152};
  pet.shiny = {7};
  // kazdy gatunek jest albo odkryty, albo brakujacy, w kazdej krainie; krainy razem daja caly katalog
  int sum = 0;
  for (int region = 0; region <= AREA_COUNT; region++) {
    index.build(pet, region, DEXF_MISSING);
    CHECK(index.count() + index.known() == index.total());
    for (int i = 0; i < index.count(); i++) {
      int16_t d = index.at(i);
      CHECK(inRegion(d, region) && !pet.isRegistered(d) && !pet.isCaught(d));
      if (i) CHECK(index.at(i - 1) < d);
    }
    if (region) sum += index.total();
  }
  CHECK(sum == PET_COUNT);

  index.build(pet, 1, DEXF_RAISED);
  CHECK(index.count() == 2 && index.at(0) == 1 && index.at(1) == 4 && index.known() == 3 && index.total() == 151);
  index.build(pet, 2, DEXF_CAUGHT);
  CHECK(index.count() == 1 && index.at(0) == 152 && index.known() == 1);
  index.build(pet, AREA_COUNT, DEXF_ALL);
  CHECK(index.count() == 10 && index.at(0) == EAST_FIRST && index.at(9) == PET_COUNT);
  index.build(pet, 0, DEXF_SHINY);
  CHECK(index.count() == 1 && index.at(0) == 7);

  for (int d = 1; d <= PET_COUNT; d++) pet.caught.insert(d);
  index.build(pet, 0, DEXF_MISSING);
  CHECK(index.count() == 0 && index.known() == PET_COUNT);

  if (failures) return 1;
  std::puts("dex_index_tests: OK");
  return 0;
}
