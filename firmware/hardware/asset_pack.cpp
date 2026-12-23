#include "asset_pack.h"
#include <Arduino.h>
#include <esp_partition.h>
#include <miniz.h>
#include "backup_image.h"
#include "dex.h"

// Keep the inflater off the ESP32 loop stack.
uint8_t *inflateAsset(const uint8_t *packed, size_t bytes, size_t length) {
  if (!packed || !length || length > 3 * 1024 * 1024) return nullptr;
  auto *state = (tinfl_decompressor *)ps_malloc(sizeof(tinfl_decompressor));
  uint8_t *out = (uint8_t *)ps_malloc(length);
  if (!state || !out) { free(state); free(out); return nullptr; }
  tinfl_init(state);
  size_t used = bytes, written = length;
  auto status = tinfl_decompress(state, packed, &used, out, out, &written,
                                 TINFL_FLAG_PARSE_ZLIB_HEADER | TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF);
  free(state);
  if (status != TINFL_STATUS_DONE || written != length || used != bytes) { free(out); return nullptr; }
  return out;
}

namespace asset_pack {
namespace {
constexpr uint32_t COUNT = DEX_COUNT * 2 + 1;  // miniatury i dwie animacje kazdego gatunku
const esp_partition_t *part = nullptr;
Header header;
Entry *table = nullptr;
bool searched = false;

bool readAt(uint32_t offset, void *out, size_t n) {
  return esp_partition_read(part, PARTITION_OFFSET + offset, out, n) == ESP_OK;
}
}  // namespace

bool validHeader(const Header &h, uint32_t expected) {
  return !memcmp(h.magic, "TWG1", 4) && h.count == expected && h.dataBytes &&
         h.dataBytes <= MAX_BYTES - sizeof(Header) - expected * sizeof(Entry);
}
bool validEntry(const Header &h, const Entry &e) {
  return e.packed && e.offset < h.dataBytes && e.packed <= h.dataBytes - e.offset;
}

bool ready() {
  if (searched) return table != nullptr;
  searched = true;
  part = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_FAT, "ffat");
  if (!part || part->size < PARTITION_OFFSET + MAX_BYTES || !readAt(0, &header, sizeof(header)) || !validHeader(header, COUNT)) {
    Serial.println("GRAPHICS missing");
    return false;
  }
  auto *entries = (Entry *)ps_malloc(COUNT * sizeof(Entry));
  if (entries && readAt(sizeof(header), entries, COUNT * sizeof(Entry)) &&
      backup_image::crc32(entries, COUNT * sizeof(Entry)) == header.check) table = entries;
  else free(entries);
  Serial.printf("GRAPHICS %s\n", table ? "ok" : "damaged");
  return table != nullptr;
}

uint8_t *load(uint32_t index, uint32_t &length) {
  if (!ready() || index >= COUNT || !validEntry(header, table[index])) return nullptr;
  const Entry e = table[index];
  auto *packed = (uint8_t *)ps_malloc(e.packed);
  uint8_t *out = packed && readAt(sizeof(header) + COUNT * sizeof(Entry) + e.offset, packed, e.packed)
                     ? inflateAsset(packed, e.packed, e.length) : nullptr;
  free(packed);
  length = e.length;
  return out;
}
}  // namespace asset_pack
