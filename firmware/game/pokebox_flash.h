#pragma once
#include <stddef.h>
#include <stdint.h>

// Surowy dostep do obszaru flash Pokeboksu (offsety liczone od poczatku obszaru). Produkcja:
// partycja ffat przez esp_partition_*; testy: pamiec z modelem NOR i wstrzykiwaniem awarii.
class PokeboxFlash {
public:
  virtual ~PokeboxFlash() {}
  virtual bool present() const = 0;
  virtual bool read(uint32_t offset, void *out, size_t len) = 0;
  virtual bool erase(uint32_t offset, size_t len) = 0;  // offset i len wyrownane do sektora (4 KB)
  virtual bool write(uint32_t offset, const void *data, size_t len) = 0;  // tylko do skasowanego obszaru
};
