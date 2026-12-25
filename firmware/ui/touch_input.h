#pragma once
#include <stdint.h>
#include <stdlib.h>

// How a finger on the round panel becomes a tap or a swipe. Small hands press long, roll the finger and
// lift it unevenly, so everything that is not clearly a swipe counts as a tap where the finger landed.
namespace touchin {
enum Gesture : uint8_t { None, Tap, Left, Right, Up, Down };

constexpr int TAP_SLIP = 70;          // about 7 mm
constexpr uint32_t TAP_MS = 4000, SWIPE_MS = 1200, FLICK_MS = 250;
constexpr int FLICK = 45;

inline Gesture classify(int dx, int dy, uint32_t ms) {
  const int ax = abs(dx), ay = abs(dy), far = ax > ay ? ax : ay, side = ax > ay ? ay : ax;
  const bool swipe = far >= TAP_SLIP && ms < SWIPE_MS && far * 2 >= side * 3;
  const bool flick = far >= FLICK && ms < FLICK_MS && far >= side * 2;
  if (swipe || flick) return ax > ay ? (dx > 0 ? Right : Left) : dy > 0 ? Down : Up;
  return far < TAP_SLIP && ms < TAP_MS ? Tap : None;
}

// The controller sometimes skips a report under a resting finger. A lift counts only when it lasts.
// `sampled` is false while the chip has nothing new; it is then not read at all.
class Contact {
 public:
  static constexpr uint32_t LIFT_MS = 25;
  bool down() const { return down_; }
  bool update(bool sampled, bool pressed, uint32_t now) {
    if (sampled && pressed) down_ = true, lifting_ = false;
    else if (sampled && down_ && !lifting_) lifting_ = true, since_ = now;
    if (lifting_ && now - since_ >= LIFT_MS) down_ = lifting_ = false;
    return down_;
  }
  bool lifting() const { return lifting_; }
  void clear() { down_ = lifting_ = false; }

 private:
  bool down_ = false, lifting_ = false;
  uint32_t since_ = 0;
};

// After a screen change the finger that caused it must leave the panel before it can press anything else.
class LiftGuard {
 public:
  static constexpr uint32_t SILENT_MS = 150;  // no report for this long: the lift itself was missed
  void hold(uint32_t now) { waiting_ = true; heard_ = now; }
  bool waiting() const { return waiting_; }
  // True while touches must be ignored.
  bool update(bool sampled, bool pressed, uint32_t now) {
    if (!waiting_) return false;
    if (sampled) {
      heard_ = now;
      if (!pressed) waiting_ = false;
    } else if (now - heard_ >= SILENT_MS) waiting_ = false;
    return waiting_;
  }

 private:
  bool waiting_ = false;
  uint32_t heard_ = 0;
};
}
