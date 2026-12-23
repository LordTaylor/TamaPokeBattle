#pragma once
#include <stddef.h>
#include <stdint.h>

// Wbudowane grafiki leza poza aplikacja, w partycji "ffat" za Pokeboksem i poczekalnia kopii.
// Wgrywa je instalator jako piaty plik (tools/pack_regions.py). Bez nich gra dziala, tylko bez obrazkow.
namespace asset_pack {
constexpr uint32_t PARTITION_OFFSET = 0x100000;  // = 0x710000 w calym flash, patrz web/manifest-world.json
constexpr uint32_t MAX_BYTES = 0x400000;

#pragma pack(push, 1)
struct Header {
  char magic[4];  // "TWG1"
  uint32_t count;
  uint32_t dataBytes;
  uint32_t check;  // CRC32 tabeli wpisow; kazdy wpis ma wlasna sume w strumieniu zlib
};
struct Entry {
  uint32_t offset, packed, length;
};
#pragma pack(pop)

bool validHeader(const Header &h, uint32_t expected);
bool validEntry(const Header &h, const Entry &e);

bool ready();  // naglowek i tabela sa poprawne i pasuja do tej wersji gry
// Rozpakowany wpis w PSRAM (zwalnia wywolujacy) albo nullptr
uint8_t *load(uint32_t index, uint32_t &length);
}  // namespace asset_pack

uint8_t *inflateAsset(const uint8_t *packed, size_t bytes, size_t length);
