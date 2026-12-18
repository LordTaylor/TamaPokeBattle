#pragma once
#include <stdint.h>

// Akcesoria rysowane na glowie stworka. Sprite PMD nie ma kotwicy glowy, wiec
// pozycje wyliczamy z pikseli aktualnej klatki: to samo dziala dla kazdej akcji.

constexpr uint8_t HAT_W = 24;
constexpr uint8_t HAT_H = 11;
constexpr uint8_t HAT_SINK = 5;  // ile pikseli kapelusza zachodzi na czubek glowy

// slomkowy kapelusz: o = kontur, y = slomka, d = cien, r = czerwona wstega
static const char *const HAT_STRAW[HAT_H] = {
  "........oooooooo........",
  ".......oyyyyyyyyo.......",
  "......oyyyyyyyyyyo......",
  "......oyyyyyyyyyyo......",
  "......orrrrrrrrrro......",
  "......orrrrrrrrrro......",
  "..oooooooooooooooooooo..",
  ".oyyyyyyyyyyyyyyyyyyyyo.",
  "oyyyyyyyyyyyyyyyyyyyyyyo",
  ".oddddddddddddddddddddo.",
  "..oooooooooooooooooooo..",
};

// kolor RGB565 znaku sprite'a, 0 = przezroczysty
inline uint16_t hatPixelColor(char c) {
  switch (c) {
    case 'o': return 0x5180;  // brazowy kontur
    case 'y': return 0xF6C4;  // slomkowy zolty
    case 'd': return 0xCD42;  // cien slomki
    case 'r': return 0xC0C3;  // wstega
    default: return 0;
  }
}

struct HeadAnchor {
  bool valid;
  int16_t topRow;   // najwyzszy nieprzezroczysty rzad klatki
  int16_t centerX;  // srodek glowy w pikselach klatki
  int16_t width;    // szerokosc glowy w pikselach klatki
};

// Szuka czubka glowy w klatce (indeksy palety, 0xFF = przezroczysty). Szerokosc
// mierzona kilka rzedow nizej niz czubek, zeby nie liczyc uszu ani antenek.
inline HeadAnchor findHeadAnchor(const uint8_t *frame, int w, int h) {
  HeadAnchor a = { false, 0, 0, 0 };
  if (!frame || w <= 0 || h <= 0) return a;
  int top = -1;
  for (int r = 0; r < h && top < 0; r++)
    for (int c = 0; c < w; c++)
      if (frame[r * w + c] != 0xFF) { top = r; break; }
  if (top < 0) return a;
  int measureRow = top + 3 < h ? top + 3 : h - 1;
  int minX = w, maxX = -1;
  for (int r = top; r <= measureRow; r++)
    for (int c = 0; c < w; c++)
      if (frame[r * w + c] != 0xFF) {
        if (c < minX) minX = c;
        if (c > maxX) maxX = c;
      }
  a.valid = true;
  a.topRow = (int16_t)top;
  a.centerX = (int16_t)((minX + maxX) / 2);
  a.width = (int16_t)(maxX - minX + 1);
  return a;
}

// Rozmiar piksela kapelusza w pikselach ekranu: kapelusz ma byc nieco szerszy niz glowa.
inline int hatPixelSize(int headWidthPx, int spriteScale) {
  int px = (headWidthPx * spriteScale * 12 / 10 + HAT_W / 2) / HAT_W;
  if (px < 2) px = 2;
  if (px > spriteScale * 2) px = spriteScale * 2;
  return px;
}
