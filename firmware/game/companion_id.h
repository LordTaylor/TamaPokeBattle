#pragma once
#include <stdint.h>

// Dodatek noszony obok czapki. Lezy w czterech najwyzszych bitach pola medali osobnika (medale zajmuja 9 bitow):
// rekord nie zmienia rozmiaru, a starsza gra zostawia te bity w spokoju. Numerow nie wolno zmieniac.
enum CompanionId : uint8_t {
  COMP_NONE = 0, COMP_FLOWER, COMP_FLAG, COMP_BALLOON, COMP_STAR, COMP_BOW, COMP_GLASSES, COMP_COUNT
};
constexpr uint8_t COMPANION_SHIFT = 12;
constexpr uint16_t MEDAL_BITS = (1 << COMPANION_SHIFT) - 1;
static_assert(COMP_COUNT <= 16, "Four bits per creature");

inline uint8_t companionOf(uint16_t medals) {
  const uint8_t id = (uint8_t)(medals >> COMPANION_SHIFT);
  return id < COMP_COUNT ? id : (uint8_t)COMP_NONE;
}
inline uint16_t withCompanion(uint16_t medals, uint8_t id) {
  return (uint16_t)((medals & MEDAL_BITS) | ((id < COMP_COUNT ? id : 0) << COMPANION_SHIFT));
}
