#pragma once
#include "pokebox_flash.h"

#include <esp_partition.h>

// Wycinek partycji "ffat" (nie montowanej jako system plikow): surowe esp_partition_*.
// Pokebox lezy na poczatku, poczekalnia kopii za nim; kazdy obiekt widzi tylko swoj wycinek.
class EspPartitionFlash : public PokeboxFlash {
public:
  EspPartitionFlash(uint32_t start, uint32_t size) : start(start), size(size) {}
  bool present() const override;
  bool read(uint32_t offset, void *out, size_t len) override;
  bool erase(uint32_t offset, size_t len) override;
  bool write(uint32_t offset, const void *data, size_t len) override;

private:
  const uint32_t start, size;
  const esp_partition_t *part() const;
  mutable const esp_partition_t *cached = nullptr;
  mutable bool searched = false;
};
