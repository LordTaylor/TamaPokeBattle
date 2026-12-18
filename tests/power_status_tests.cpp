#include <cstdio>

#include "../power_status.h"
#include "../display_idle.h"

uint32_t gMockMillis = 0;

static int failures = 0;

static void check(bool ok, const char *what) {
  if (!ok) {
    std::printf("FAIL: %s\n", what);
    failures++;
  }
}

static void testTouchDimming() {
  gMockMillis = 1000;
  delay(1);  // Touch arrives after loop() sampled its start time.
  const uint32_t touched = millis();
  check(displayDimStage(touched) == 0, "press does not dim the display");
  delay(100);
  check(displayDimStage(millis()) == 0, "release does not dim the display");
  gMockMillis = touched + 90000;
  check(displayDimStage(touched) == 0, "full brightness for 90 seconds");
  delay(1);
  check(displayDimStage(touched) == 1, "first dim stage");
  gMockMillis = touched + 300000;
  check(displayDimStage(touched) == 1, "first stage through five minutes");
  delay(1);
  check(displayDimStage(touched) == 2, "second dim stage");
  check(displayDimStage(millis()) == 0, "touch wakes dimmed screen");
  gMockMillis = 1;
  check(displayDimStage(UINT32_MAX-3) == 0, "touch across millis rollover");
}

int main() {
  testTouchDimming();
  check(powerStateOf(-1, false, true) == POWER_NO_BATTERY, "no battery hides chip even on USB");
  check(powerStateOf(-1, true, true) == POWER_NO_BATTERY, "no battery wins over charging flag");
  check(powerStateOf(80, true, true) == POWER_CHARGING, "charging on USB");
  check(powerStateOf(100, false, true) == POWER_USB, "plugged but not charging is USB, not battery");
  check(powerStateOf(55, false, false) == POWER_BATTERY, "unplugged is battery");
  check(powerStateOf(0, false, false) == POWER_BATTERY, "0 percent is still a battery");

  check(powerChipKey(50, POWER_BATTERY) != powerChipKey(50, POWER_CHARGING), "state change changes key");
  check(powerChipKey(50, POWER_BATTERY) != powerChipKey(51, POWER_BATTERY), "percent change changes key");
  check(powerChipKey(250, POWER_BATTERY) == powerChipKey(100, POWER_BATTERY), "percent clamped high");
  check(powerChipKey(-5, POWER_NO_BATTERY) == powerChipKey(0, POWER_NO_BATTERY), "percent clamped low");

  check(lipoPercentFromMv(4203) == 100, "4.2V is full");
  check(lipoPercentFromMv(3300) == 0 && lipoPercentFromMv(3000) == 0, "empty clamp");
  check(lipoPercentFromMv(3750) == 45, "interpolation between points");
  check(lipoPercentFromMv(4150) == 96, "interpolation near full");
  check(resolveBatteryPercent(-1, 4200) == -1, "no battery stays -1");
  check(resolveBatteryPercent(0, 4203) == 100, "gauge 0 at 4.2V falls back to voltage");
  check(resolveBatteryPercent(0, 3300) == 0, "gauge 0 at empty voltage stays 0");
  check(resolveBatteryPercent(64, 3000) == 64, "valid gauge value is trusted");

  if (failures) return 1;
  std::printf("power status tests: OK\n");
  return 0;
}
