#pragma once
#include <stdint.h>

// Przytrzymanie przycisku dla akcji nieodwracalnych (wypuszczenie stworka). Bez zaleznosci od ekranu.
// Po wykonaniu albo anulowaniu gest pozostaje przejety do podniesienia palca, wiec nie kliknie
// niczego na ekranie, ktory pojawi sie pod spodem.
class HoldConfirm {
public:
  static constexpr uint32_t HOLD_MS = 2000;
  static constexpr uint32_t GRACE_MS = 60;   // kontroler dotyku gubi pojedyncze probki
  static constexpr uint32_t STALL_MS = 500;  // tak dluga przerwa w odczycie nie jest ciaglym trzymaniem

  void begin(uint32_t now) {
    phase = Holding;
    started = lastSeen = now;
  }
  bool captured() const { return phase != Idle; }
  bool holding() const { return phase == Holding; }

  // inside: palec nad przyciskiem, a przycisk nadal na ekranie. true = wykonaj akcje (dokladnie raz).
  bool poll(uint32_t now, bool pressed, bool inside) {
    if (phase == Idle) return false;
    if (!pressed) {
      if (now - lastSeen >= GRACE_MS) phase = Idle;
      return false;
    }
    const bool stalled = now - lastSeen > STALL_MS;
    lastSeen = now;
    if (phase != Holding) return false;
    if (!inside || stalled) {
      phase = Spent;
      return false;
    }
    if (now - started < HOLD_MS) return false;
    phase = Spent;
    return true;
  }

  uint8_t percent(uint32_t now) const {
    if (phase != Holding) return 0;
    const uint32_t t = now - started;
    return t >= HOLD_MS ? 100 : (uint8_t)(t * 100 / HOLD_MS);
  }

private:
  enum Phase : uint8_t { Idle, Holding, Spent };
  Phase phase = Idle;
  uint32_t started = 0, lastSeen = 0;
};
