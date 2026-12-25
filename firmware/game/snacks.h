#pragma once
#include <stdint.h>

namespace snacks {
struct Recipe { uint8_t food, joy, energy; };
// Food only lifts a tired pet up to the cap; the rest comes from sleep.
constexpr uint8_t energyGain(uint8_t now, uint8_t amount, uint8_t cap) {
  return now >= cap ? 0 : amount < cap - now ? amount : cap - now;
}
enum Dish : uint8_t { Poffin, Onigiri, Muffin, Water, Count };
constexpr Recipe recipes[Count] = {
  {24,12,0}, {40,0,10}, {14,20,0}, {0,0,15}
};
}
