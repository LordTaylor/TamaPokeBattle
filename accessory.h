#pragma once
#include <stdint.h>

// Akcesoria rysowane na glowie stworka. Sprite PMD nie ma kotwicy glowy, wiec
// pozycje wyliczamy z pikseli aktualnej klatki: to samo dziala dla kazdej akcji.

constexpr uint8_t HAT_W = 24;
constexpr uint8_t HAT_H = 11;
constexpr uint8_t HAT_SINK = 5;  // ile pikseli kapelusza zachodzi na czubek glowy

// Plecionka z czerwona wstazka i listkiem.
static const char *const HAT_STRAW[HAT_H] = {
  "........oooooooo........",
  ".......oyyydyyyyo.......",
  "......oydyyyyydyyo..oo..",
  "......oyyyydyyyyyooogo..",
  "......orrrrrrrrroggoo...",
  ".....oorrrrrrrrrrooo....",
  "..oooyyyyyyyyyyyyyyyoo..",
  ".oyyydyyydyyydyyydyyyyo.",
  "oyydyyydyyydyyydyyydyyyo",
  ".oddddddddddddddddddddo.",
  "..oooooooooooooooooooo..",
};

// kolor RGB565 znaku sprite'a, 0 = przezroczysty
inline uint16_t hatPixelColor(char c) {
  switch (c) {
    case 'o': return 0x5180;  // brazowy kontur
    case 'y': return 0xF6C4;  // slomkowy zolty
    case 'd': return 0xCD42;  // cien slomki
    case 'r': return 0xF904;  // RGB565: 255, 32, 33
    case 'g': return 0xAEE5;
    default: return 0;
  }
}

struct HeadAnchor {
  bool valid;
  int16_t topRow;    // rzad, na ktorym siada kapelusz (pierwszy dosc szeroki rzad glowy)
  int16_t centerX2;  // dwukrotny srodek glowy (minX + maxX + 1): bez gubienia pol piksela
  int16_t width;     // szerokosc glowy w pikselach klatki
};

constexpr int HEAD_MIN_ROW_PX = 3;  // rzad wezszy niz to to antenka, ucho albo czub

// Szuka glowy w klatce (indeksy palety, 0xFF = przezroczysty). Za czubek uznaje
// pierwszy rzad z co najmniej HEAD_MIN_ROW_PX pikselami, wiec pojedyncza antenka
// czy wlos nie ciagna kapelusza w gore. Szerokosc mierzona w tym i 3 kolejnych rzedach.
inline HeadAnchor findHeadAnchor(const uint8_t *frame, int w, int h) {
  HeadAnchor a = { false, 0, 0, 0 };
  if (!frame || w <= 0 || h <= 0) return a;
  int top = -1, firstAny = -1;
  for (int r = 0; r < h && top < 0; r++) {
    int n = 0;
    for (int c = 0; c < w; c++)
      if (frame[r * w + c] != 0xFF) n++;
    if (n > 0 && firstAny < 0) firstAny = r;
    if (n >= HEAD_MIN_ROW_PX) top = r;
  }
  if (top < 0) top = firstAny;  // bardzo waski sprite: zostaje najwyzszy piksel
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
  a.centerX2 = (int16_t)(minX + maxX + 1);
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
