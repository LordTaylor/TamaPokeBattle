#pragma once
#include <stdint.h>

namespace snacks {
struct Recipe { uint8_t food, joy, energy; };
enum Dish : uint8_t { Poffin, Onigiri, Muffin, Water, Count };
constexpr Recipe recipes[Count] = {
  {24,12,0}, {40,0,10}, {14,20,0}, {0,0,25}
};
}
