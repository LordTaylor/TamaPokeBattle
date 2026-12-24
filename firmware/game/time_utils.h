#pragma once

#include <stdint.h>

// Sichere Vergleiche fuer millis()-Deadlines. Durch die signed Differenz
// funktionieren sie auch, wenn der 32-Bit-Zaehler nach rund 49 Tagen umspringt.
inline bool deadlineActive(uint32_t now, uint32_t deadline) {
  return deadline != 0 && (int32_t)(now - deadline) < 0;
}

inline bool deadlineReached(uint32_t now, uint32_t deadline) {
  return deadline != 0 && (int32_t)(now - deadline) >= 0;
}

inline uint32_t deadlineRemaining(uint32_t now, uint32_t deadline) {
  return deadlineActive(now, deadline) ? deadline - now : 0;
}

constexpr uint32_t CLOCK_START = 1767225600UL;  // 2026-01-01, a clock that was never set

// The clock screen sets hours and minutes only: take the nearest such moment, so a
// correction across midnight moves the date with it.
inline uint32_t nearestTimeOfDay(uint32_t base, uint8_t hour, uint8_t minute) {
  const uint32_t day = 86400UL;
  uint32_t e = base / day * day + hour * 3600UL + minute * 60UL;
  if (e > base + day / 2 && e >= CLOCK_START + day) e -= day;
  else if (e + day / 2 < base) e += day;
  return e;
}
