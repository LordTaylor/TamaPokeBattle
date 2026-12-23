#include "backup_codec.h"
#include <string.h>

namespace backup_image {

const char MAGIC[4] = { 'T', 'B', 'K', '5' };

uint32_t crc32(const void *data, size_t length, uint32_t previous) {
  static const uint32_t NIBBLE[16] = {
    0x00000000, 0x1DB71064, 0x3B6E20C8, 0x26D930AC, 0x76DC4190, 0x6B6B51F4, 0x4DB26158, 0x5005713C,
    0xEDB88320, 0xF00F9344, 0xD6D6A3E8, 0xCB61B38C, 0x9B64C2B0, 0x86D3D2D4, 0xA00AE278, 0xBDBDF21C,
  };
  const uint8_t *p = static_cast<const uint8_t *>(data);
  uint32_t crc = ~previous;
  for (size_t i = 0; i < length; i++) {
    crc ^= p[i];
    crc = (crc >> 4) ^ NIBBLE[crc & 15];
    crc = (crc >> 4) ^ NIBBLE[crc & 15];
  }
  return ~crc;
}

uint32_t imageId(const uint8_t *data, size_t length) {
  return crc32(data, length > CRC_BYTES ? length - CRC_BYTES : length);
}

void Writer::put(const void *data, size_t n) {
  if (overflow || n > capacity - at) {
    overflow = true;
    return;
  }
  if (n) memcpy(out + at, data, n);
  at += n;
}
size_t Writer::openSection() {
  const SectionHeader empty = {};
  const size_t start = at;
  put(&empty, sizeof(empty));
  return start;
}
void Writer::closeSection(size_t start, uint16_t id) {
  if (overflow) return;
  SectionHeader h;
  h.id = id;
  h.flags = SEC_REQUIRED;
  h.length = (uint32_t)(at - start - sizeof(h));
  h.crc = crc32(out + start + sizeof(h), h.length);
  memcpy(out + start, &h, sizeof(h));
}

void setWhat(char (&what)[16], const char *text) {
  strncpy(what, text, sizeof(what) - 1);
  what[sizeof(what) - 1] = 0;
}

uint8_t numberBytes(uint8_t type) {
  switch (type) {
    case BK_BOOL: case BK_U8: return 1;
    case BK_U16: case BK_I16: return 2;
    case BK_U32: return 4;
    default: return 0;  // tekst i blob maja wlasna dlugosc
  }
}

int64_t readNumber(uint8_t type, const uint8_t *data) {
  uint32_t raw = 0;
  for (uint8_t i = 0; i < numberBytes(type); i++) raw |= (uint32_t)data[i] << (8 * i);
  return type == BK_I16 ? (int64_t)(int16_t)raw : (int64_t)raw;
}

// fallback wraca takze przy bledzie odczytu, dlatego exportKey() czyta z dwoma roznymi
int64_t loadNumber(Preferences &nvs, const BackupKey &k, uint8_t fallback) {
  switch (k.type) {
    case BK_BOOL: return nvs.getBool(k.name, fallback != 0);
    case BK_U8: return nvs.getUChar(k.name, fallback);
    case BK_U16: return nvs.getUShort(k.name, fallback);
    case BK_I16: return nvs.getShort(k.name, fallback);
    default: return nvs.getUInt(k.name, fallback);
  }
}

void putKey(Writer &w, const BackupKey &k, const void *data, uint16_t length) {
  const uint8_t nameLength = (uint8_t)strlen(k.name);
  const uint8_t type = k.type;
  w.put(&nameLength, 1);
  w.put(k.name, nameLength);
  w.put(&type, 1);
  w.put(&length, 2);
  w.put(data, length);
}

void putNumber(Writer &w, const BackupKey &k, int64_t value) {
  uint8_t raw[4];
  const uint8_t n = numberBytes(k.type);
  for (uint8_t i = 0; i < n; i++) raw[i] = (uint8_t)((uint64_t)value >> (8 * i));
  putKey(w, k, raw, n);
}

bool exportKey(Writer &w, Preferences &nvs, const BackupKey &k) {
  if (k.type == BK_BLOB) {
    uint8_t blob[BACKUP_BLOB_MAX];
    const size_t n = nvs.getBytesLength(k.name);
    if (n < (size_t)k.min || n > (size_t)k.max || n > sizeof(blob)) return false;
    if (nvs.getBytes(k.name, blob, n) != n) return false;
    putKey(w, k, blob, (uint16_t)n);
    return true;
  }
  if (k.type == BK_STR) {
    char text[32] = "";
    nvs.getString(k.name, text, sizeof(text));
    text[sizeof(text) - 1] = 0;
    putKey(w, k, text, (uint16_t)strlen(text));
    return true;
  }
  const int64_t v = loadNumber(nvs, k, 0);
  if (v != loadNumber(nvs, k, 1)) return false;
  putNumber(w, k, v);
  return true;
}

bool nextKey(const uint8_t *keys, size_t bytes, size_t &at, KeyRecord &r) {
  if (bytes - at < 1) return false;
  r.nameLength = keys[at];
  if (r.nameLength == 0 || r.nameLength > 15 || bytes - at < (size_t)r.nameLength + 4) return false;
  r.name = reinterpret_cast<const char *>(keys + at + 1);
  at += 1 + r.nameLength;
  r.type = keys[at];
  r.length = (uint16_t)(keys[at + 1] | keys[at + 2] << 8);
  at += 3;
  if (bytes - at < r.length) return false;
  r.data = keys + at;
  at += r.length;
  return true;
}

bool sameName(const KeyRecord &r, const char *name) {
  return strlen(name) == r.nameLength && memcmp(r.name, name, r.nameLength) == 0;
}

Writer startImage(uint8_t *out, size_t capacity) {
  if (!out || capacity < sizeof(Header) + CRC_BYTES) {
    Writer none{ out, 0 };
    none.overflow = true;
    return none;
  }
  Writer w{ out, (capacity < MAX_BYTES ? capacity : MAX_BYTES) - CRC_BYTES };
  const Header h = {};
  w.put(&h, sizeof(h));
  return w;
}

size_t finishImage(Writer &w, Header &h, const char *fw, uint32_t created) {
  if (w.overflow) return 0;
  memcpy(h.magic, MAGIC, sizeof(MAGIC));
  h.format = h.minReader = FORMAT;
  h.total = (uint32_t)(w.at + CRC_BYTES);
  h.headerBytes = sizeof(h);
  h.dexCount = PET_COUNT;
  h.created = created;
  strncpy(h.fw, fw, sizeof(h.fw) - 1);
  memcpy(w.out, &h, sizeof(h));
  const uint32_t crc = crc32(w.out, w.at);
  memcpy(w.out + w.at, &crc, sizeof(crc));
  return h.total;
}

bool findRecord(const Info &info, const char *name, KeyRecord &r) {
  size_t at = 0;
  while (at < info.keysBytes && nextKey(info.keys, info.keysBytes, at, r))
    if (sameName(r, name)) return true;
  return false;
}

}  // namespace backup_image
