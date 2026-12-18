#include <cstring>
#include <iostream>

#include "accessory.h"

static int failures = 0;

#define EXPECT_EQ(actual, expected) do { \
  auto a = (actual); \
  auto e = (expected); \
  if (!(a == e)) { \
    std::cerr << "FEHLER: " << __FILE__ << ":" << __LINE__ << ": " << #actual \
              << " war " << +a << ", erwartet " << +e << "\n"; \
    failures++; \
  } \
} while (0)

#define EXPECT_TRUE(expr) EXPECT_EQ(!!(expr), true)

static void testHatSpriteShape() {
  int ribbon = 0;
  for (int r = 0; r < HAT_H; r++) {
    EXPECT_EQ((int)strlen(HAT_STRAW[r]), (int)HAT_W);
    for (int c = 0; c < HAT_W; c++) {
      char ch = HAT_STRAW[r][c];
      if (ch == 'r') {
        ++ribbon;
        uint16_t color = hatPixelColor(ch);
        EXPECT_EQ(color >> 11, 31);
        EXPECT_EQ((color >> 5) & 63, 8);
        EXPECT_EQ(color & 31, 4);
      }
      EXPECT_TRUE(ch == '.' || hatPixelColor(ch) != 0);
    }
  }
  EXPECT_EQ(ribbon, 19);
}

static void testAnchorFindsTopAndCenter() {
  // 10x8: glowa 4 px szeroka od rzedu 2, kolumny 3..6
  uint8_t f[80];
  memset(f, 0xFF, sizeof(f));
  for (int r = 2; r < 8; r++)
    for (int c = 3; c <= 6; c++) f[r * 10 + c] = 1;
  HeadAnchor ha = findHeadAnchor(f, 10, 8);
  EXPECT_TRUE(ha.valid);
  EXPECT_EQ(ha.topRow, 2);
  EXPECT_EQ(ha.centerX2, 10);
  EXPECT_EQ(ha.width, 4);
}

static void testAnchorIgnoresEarsBelowMeasureRows() {
  // czubek glowy w rzedzie 1; uszy dopiero w rzedzie 6 nie zmieniaja szerokosci
  uint8_t f[100];
  memset(f, 0xFF, sizeof(f));
  for (int r = 1; r < 10; r++)
    for (int c = 4; c <= 6; c++) f[r * 10 + c] = 1;
  f[6 * 10 + 0] = 1;
  f[6 * 10 + 9] = 1;
  HeadAnchor ha = findHeadAnchor(f, 10, 10);
  EXPECT_EQ(ha.width, 3);
  EXPECT_EQ(ha.centerX2, 11);
}

static void testAnchorSkipsSingleAntenna() {
  // antenka 1 px w rzedach 0..1, glowa (6 px) od rzedu 2
  uint8_t f[80];
  memset(f, 0xFF, sizeof(f));
  f[0 * 10 + 4] = 1;
  f[1 * 10 + 4] = 1;
  for (int r = 2; r < 8; r++)
    for (int c = 2; c <= 7; c++) f[r * 10 + c] = 1;
  HeadAnchor ha = findHeadAnchor(f, 10, 8);
  EXPECT_EQ(ha.topRow, 2);
  EXPECT_EQ(ha.width, 6);
}

static void testAnchorEmptyFrame() {
  uint8_t f[16];
  memset(f, 0xFF, sizeof(f));
  EXPECT_TRUE(!findHeadAnchor(f, 4, 4).valid);
  EXPECT_TRUE(!findHeadAnchor(nullptr, 4, 4).valid);
}

static void testHatPixelSizeClamped() {
  EXPECT_EQ(hatPixelSize(1, 1), 2);   // minimum 2 px
  EXPECT_TRUE(hatPixelSize(200, 5) <= 10);
  EXPECT_TRUE(hatPixelSize(16, 5) >= 3);
}

int main() {
  testHatSpriteShape();
  testAnchorFindsTopAndCenter();
  testAnchorIgnoresEarsBelowMeasureRows();
  testAnchorSkipsSingleAntenna();
  testAnchorEmptyFrame();
  testHatPixelSizeClamped();
  if (failures) {
    std::cerr << failures << " Fehler\n";
    return 1;
  }
  std::cout << "accessory_tests: OK\n";
  return 0;
}
