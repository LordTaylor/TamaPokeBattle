#include "pvp_ui_text.h"

#include <string.h>

#include "pvp_ui_theme.h"

namespace {

// floor(sqrt(v)) for v >= 0
int isqrt(long v) {
  if (v <= 0) return 0;
  long r = 0;
  while ((r + 1) * (r + 1) <= v) r++;
  return (int)r;
}

long chordSquare(int y) {
  long dy = y - pvpui::SCREEN_CY;
  long r = pvpui::SCREEN_R;
  return r * r - dy * dy;
}

}  // namespace

int pvpChordHalfWidth(int y) { return isqrt(chordSquare(y)); }

int pvpUsableWidth(int y) {
  int w = isqrt(4 * chordSquare(y)) - 2 * pvpui::EDGE_MARGIN;  // 2*sqrt(.) without early rounding
  return w > 0 ? w : 0;
}

int pvpTextWidth(int chars, int textSize) { return chars * pvpui::CHAR_PX * textSize; }

int pvpMaxChars(int yTop, int yBottom, int textSize) {
  if (textSize <= 0) return 0;
  int dTop = yTop > pvpui::SCREEN_CY ? yTop - pvpui::SCREEN_CY : pvpui::SCREEN_CY - yTop;
  int dBottom = yBottom > pvpui::SCREEN_CY ? yBottom - pvpui::SCREEN_CY : pvpui::SCREEN_CY - yBottom;
  int farthest = dTop >= dBottom ? yTop : yBottom;
  return pvpUsableWidth(farthest) / (pvpui::CHAR_PX * textSize);
}

int pvpCenterX(int textPx) { return pvpui::SCREEN_CX - textPx / 2; }

void pvpFitText(const char *src, char *dst, size_t dstSize, int maxChars) {
  if (dstSize == 0) return;
  size_t cap = dstSize - 1;
  size_t limit = maxChars > 0 ? (size_t)maxChars : 0;
  if (limit > cap) limit = cap;
  // Limits count letters; a Polish one takes two bytes and must not be cut in half.
  const size_t len = strlen(src);
  size_t letters = 0;
  for (size_t i = 0; i < len; i++) letters += (src[i] & 0xC0) != 0x80;
  if (letters <= limit && len <= cap) {
    memcpy(dst, src, len);
    dst[len] = 0;
    return;
  }
  const size_t wanted = limit > 2 ? limit - 2 : 0, dots = limit - wanted;
  size_t keep = 0, kept = 0;
  while (keep < len && kept < wanted) {
    size_t next = keep + 1;
    while ((src[next] & 0xC0) == 0x80) next++;
    if (next + dots > cap) break;
    keep = next;
    kept++;
  }
  memcpy(dst, src, keep);
  for (size_t i = 0; i < dots; i++) dst[keep + i] = '.';
  dst[keep + dots] = 0;
}
