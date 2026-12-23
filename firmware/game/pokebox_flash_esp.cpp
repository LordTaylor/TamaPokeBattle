#include "pokebox_flash_esp.h"
#include "pokebox.h"
#include <esp_partition.h>

const esp_partition_t *EspPartitionFlash::part() const {
  if (!searched) {
    searched = true;
    cached = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_FAT, "ffat");
    if (cached && cached->size < start + size) cached = nullptr;
  }
  return cached;
}

bool EspPartitionFlash::present() const { return part() != nullptr; }

bool EspPartitionFlash::read(uint32_t offset, void *out, size_t len) {
  const esp_partition_t *p = part();
  return p && offset <= size && len <= size - offset && esp_partition_read(p, start + offset, out, len) == ESP_OK;
}

bool EspPartitionFlash::erase(uint32_t offset, size_t len) {
  const esp_partition_t *p = part();
  return p && offset % PBX_SECTOR == 0 && len % PBX_SECTOR == 0 && offset <= size && len <= size - offset &&
         esp_partition_erase_range(p, start + offset, len) == ESP_OK;
}

bool EspPartitionFlash::write(uint32_t offset, const void *data, size_t len) {
  const esp_partition_t *p = part();
  return p && offset <= size && len <= size - offset && esp_partition_write(p, start + offset, data, len) == ESP_OK;
}
