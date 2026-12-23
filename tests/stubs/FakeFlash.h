#pragma once
// Flash NOR w pamieci dla testow Pokeboksu: zapis tylko 1->0, kasowanie do 0xFF, awaria "po N operacjach".
#include <cstring>
#include <vector>

#include "pokebox_flash.h"

struct FlashPowerLoss {};

class FakeFlash : public PokeboxFlash {
public:
  std::vector<uint8_t> mem;
  int crashAfter = -1;      // N operacji sie uda, (N+1)-sza zostaje przerwana w polowie
  size_t tornBytes = 7;     // ile bajtow zapisu zdazy trafic do flash przy przerwaniu
  bool failRead = false, failErase = false, failWrite = false;
  int writeViolations = 0;  // proby ustawienia bitu 0->1 bez kasowania
  int ops = 0;
  int *budget = nullptr;  // wspolny z Preferences licznik operacji, zamiast crashAfter
  bool hasPartition = true;

  explicit FakeFlash(size_t n) : mem(n, 0xFF) {}

  bool present() const override { return hasPartition; }

  bool read(uint32_t off, void *out, size_t len) override {
    if (failRead || off + len > mem.size()) return false;
    std::memcpy(out, mem.data() + off, len);
    return true;
  }
  bool erase(uint32_t off, size_t len) override {
    if (off % 4096 || len % 4096 || off + len > mem.size()) return false;
    if (failErase) return false;
    if (tick()) {  // przerwane kasowanie: pierwszy sektor w stanie posrednim
      std::memset(mem.data() + off, 0x5A, 4096);
      throw FlashPowerLoss{};
    }
    std::memset(mem.data() + off, 0xFF, len);
    return true;
  }
  bool write(uint32_t off, const void *data, size_t len) override {
    if (off + len > mem.size() || failWrite) return false;
    const uint8_t *d = static_cast<const uint8_t *>(data);
    bool torn = tick();
    size_t n = torn ? (tornBytes < len ? tornBytes : len) : len;
    for (size_t i = 0; i < n; i++) {
      if (d[i] & ~mem[off + i]) writeViolations++;
      mem[off + i] &= d[i];
    }
    if (torn) throw FlashPowerLoss{};
    return true;
  }

private:
  bool tick() {
    ops++;
    if (budget) {
      if (*budget == 0) return true;
      if (*budget > 0) --*budget;
      return false;
    }
    if (crashAfter < 0) return false;
    if (crashAfter == 0) return true;
    crashAfter--;
    return false;
  }
};
