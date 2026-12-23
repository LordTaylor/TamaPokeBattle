#include "backup_image.h"
#include <string.h>

namespace backup_image {

namespace {
const char MAGIC[4] = { 'T', 'B', 'K', '5' };
constexpr size_t CRC_BYTES = 4;

// Zapis do bufora z kontrola miejsca; po przepelnieniu kolejne zapisy nic nie robia.
struct Writer {
  uint8_t *out;
  size_t capacity;
  size_t at = 0;
  bool overflow = false;

  void put(const void *data, size_t n) {
    if (overflow || n > capacity - at) {
      overflow = true;
      return;
    }
    if (n) memcpy(out + at, data, n);
    at += n;
  }
  size_t openSection() {
    const SectionHeader empty = {};
    const size_t start = at;
    put(&empty, sizeof(empty));
    return start;
  }
  void closeSection(size_t start, uint16_t id) {
    if (overflow) return;
    SectionHeader h;
    h.id = id;
    h.flags = SEC_REQUIRED;
    h.length = (uint32_t)(at - start - sizeof(h));
    h.crc = crc32(out + start + sizeof(h), h.length);
    memcpy(out + start, &h, sizeof(h));
  }
};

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

// Zwraca false, gdy klucz istnieje, ale nie da sie go wiernie odczytac.
bool exportKey(Writer &w, Preferences &nvs, const BackupKey &k) {
  if (k.type == BK_BLOB) {
    uint8_t blob[256];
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
  uint8_t raw[4];
  const uint8_t n = numberBytes(k.type);
  for (uint8_t i = 0; i < n; i++) raw[i] = (uint8_t)((uint64_t)v >> (8 * i));
  putKey(w, k, raw, n);
  return true;
}

struct KeyRecord {
  const char *name;
  uint8_t nameLength, type;
  uint16_t length;
  const uint8_t *data;
};

// Jeden rekord sekcji kluczy; at przesuwa sie za niego. false = uciety albo bledny.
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

int findSpec(const KeyRecord &r) {
  for (size_t i = 0; i < BACKUP_KEY_COUNT; i++)
    if (sameName(r, BACKUP_KEYS[i].name)) return (int)i;
  return -1;
}

// Sprawdza rekord wzgledem tabeli i wypelnia wartosc po zastosowaniu reguly.
bool decode(const BackupKey &k, const KeyRecord &r, Value &v) {
  if (r.type != k.type) return false;
  v = Value{};
  v.length = r.length;
  if (k.type == BK_STR || k.type == BK_BLOB) {
    v.data = r.data;
    if (k.type == BK_STR && memchr(r.data, 0, r.length)) return false;
    return r.length >= k.min && r.length <= k.max;
  }
  if (r.length != numberBytes(k.type)) return false;
  v.num = readNumber(k.type, r.data);
  if (v.num >= k.min && v.num <= k.max) return true;
  if (k.rule == BK_REJECT) return false;
  v.num = k.rule == BK_NONE ? 0xFF : v.num < k.min ? k.min : k.max;
  return true;
}

Result parseKeys(Info &info) {
  bool seen[BACKUP_KEY_COUNT] = {};
  size_t at = 0;
  while (at < info.keysBytes) {
    KeyRecord r;
    if (!nextKey(info.keys, info.keysBytes, at, r)) return IMG_DAMAGED;
    const int i = findSpec(r);
    if (i < 0) {
      info.unknownKeys++;
      continue;
    }
    setWhat(info.what, BACKUP_KEYS[i].name);
    Value v;
    if (seen[i] || !decode(BACKUP_KEYS[i], r, v)) return IMG_BAD_VALUE;
    seen[i] = true;
  }
  for (size_t i = 0; i < BACKUP_KEY_COUNT; i++) {
    if (!BACKUP_KEYS[i].required || seen[i]) continue;
    setWhat(info.what, BACKUP_KEYS[i].name);
    return IMG_MISSING;
  }
  return IMG_OK;
}

int64_t numberOf(const Info &info, const char *name) {
  for (const BackupKey &k : BACKUP_KEYS) {
    Value v;
    if (strcmp(k.name, name) == 0) return find(info, k, v) ? v.num : 0;
  }
  return 0;
}

bool allZero(const PetSlot &s) {
  static const PetSlot empty = {};
  return memcmp(&s, &empty, sizeof(s)) == 0;
}

// uid wczesniejszych osobnikow: aktywny, druzyna, potem rekordy Pokeboksu przed boxEnd
bool uidTaken(const Info &info, uint32_t activeUid, uint32_t uid, uint8_t teamEnd, uint16_t boxEnd) {
  if (uid == activeUid) return true;
  for (uint8_t i = 0; i < teamEnd; i++)
    if (slotAt(info.team, i).uid == uid) return true;
  for (uint16_t i = 0; i < boxEnd; i++) {
    const PetSlot s = slotAt(info.box, i);
    if (s.uid == uid && petSlotValid(s, DEX_COUNT)) return true;
  }
  return false;
}

Result parseCreatures(Info &info) {
  const int64_t species = numberOf(info, "dexn");
  const uint32_t activeUid = species >= 1 ? (uint32_t)numberOf(info, "uid") : 0;
  setWhat(info.what, "dexn");
  if (species == 0 || species != info.header.activeSpecies) return IMG_BAD_VALUE;
  setWhat(info.what, "uid");
  if (species >= 1 && activeUid == 0) return IMG_BAD_VALUE;

  setWhat(info.what, "team");
  uint8_t members = 0;
  for (uint8_t i = 0; i < TEAM_SIZE; i++) {
    const PetSlot s = slotAt(info.team, i);
    if (allZero(s)) continue;
    if (!petSlotValid(s, DEX_COUNT) || s.nick[sizeof(s.nick) - 1]) return IMG_BAD_VALUE;
    if (uidTaken(info, activeUid, s.uid, i, 0)) return IMG_DUPLICATE;
    members++;
  }
  if (members != info.header.teamCount) return IMG_BAD_VALUE;

  setWhat(info.what, "box");
  for (uint16_t i = 0; i < info.header.boxCount; i++) {
    const PetSlot s = slotAt(info.box, i);
    if (petSlotEmpty(s)) return IMG_BAD_VALUE;
    if (!petSlotValid(s, DEX_COUNT)) info.boxUnknown++;
    else if (uidTaken(info, activeUid, s.uid, TEAM_SIZE, i)) return IMG_DUPLICATE;
  }
  return IMG_OK;
}

Result parseSections(const uint8_t *data, size_t end, Info &info) {
  size_t at = info.header.headerBytes;
  if (at < sizeof(Header) || at > end) return IMG_DAMAGED;
  for (uint8_t n = 0; n < info.header.sections; n++) {
    SectionHeader s;
    if (end - at < sizeof(s)) return IMG_DAMAGED;
    memcpy(&s, data + at, sizeof(s));
    at += sizeof(s);
    if (s.length > end - at) return IMG_DAMAGED;
    const uint8_t *body = data + at;
    if (crc32(body, s.length) != s.crc) return IMG_DAMAGED;
    at += s.length;
    const uint8_t **slot = s.id == SEC_KEYS ? &info.keys : s.id == SEC_TEAM ? &info.team : s.id == SEC_BOX ? &info.box : nullptr;
    if (!slot) {
      if (s.flags & SEC_REQUIRED) return IMG_NEWER;
      continue;
    }
    if (*slot) return IMG_DAMAGED;  // ta sama sekcja drugi raz
    *slot = body;
    if (s.id == SEC_KEYS) info.keysBytes = s.length;
    else if (s.id == SEC_TEAM && s.length != TEAM_SIZE * sizeof(PetSlot)) return IMG_DAMAGED;
    else if (s.id == SEC_BOX && s.length != info.header.boxCount * sizeof(PetSlot)) return IMG_DAMAGED;
  }
  if (at != end) return IMG_DAMAGED;
  info.hasBox = info.box != nullptr;
  if (!info.hasBox && info.header.boxCount) return IMG_DAMAGED;
  if (info.header.boxCount > PBX_CAPACITY) return IMG_DAMAGED;
  if (info.keys && info.team) return IMG_OK;
  setWhat(info.what, info.keys ? "team" : "keys");
  return IMG_MISSING;
}
}  // namespace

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

PetSlot slotAt(const uint8_t *records, uint16_t index) {
  PetSlot s;
  memcpy(&s, records + (size_t)index * sizeof(s), sizeof(s));  // obraz nie jest wyrownany
  return s;
}

bool find(const Info &info, const BackupKey &key, Value &value) {
  size_t at = 0;
  KeyRecord r;
  while (at < info.keysBytes && nextKey(info.keys, info.keysBytes, at, r))
    if (sameName(r, key.name)) return decode(key, r, value);
  return false;
}

Result parse(const uint8_t *data, size_t length, Info &info) {
  info = Info{};
  if (!data || length < sizeof(MAGIC) || memcmp(data, MAGIC, sizeof(MAGIC))) return IMG_NOT_BACKUP;
  if (length < sizeof(Header) + CRC_BYTES) return IMG_DAMAGED;
  memcpy(&info.header, data, sizeof(Header));
  info.header.fw[FW_BYTES - 1] = 0;
  if (length > MAX_BYTES || info.header.total != length) return IMG_DAMAGED;
  const size_t end = length - CRC_BYTES;
  uint32_t stored;
  memcpy(&stored, data + end, sizeof(stored));
  if (stored != crc32(data, end)) return IMG_DAMAGED;  // przed wersja: uszkodzony plik nie udaje nowszego
  if (info.header.minReader > FORMAT || info.header.dexCount > DEX_COUNT) return IMG_NEWER;
  Result r = parseSections(data, end, info);
  if (r == IMG_OK) r = parseKeys(info);
  if (r == IMG_OK) r = parseCreatures(info);
  if (r == IMG_OK) info.what[0] = 0;
  return r;
}

Result build(Preferences &nvs, const PetTeam &team, const Pokebox &box, const char *fw, uint32_t created,
             uint8_t *out, size_t capacity, BuildReport &report) {
  report = BuildReport{};
  if (!out || capacity < sizeof(Header) + CRC_BYTES) return IMG_TOO_BIG;
  Writer w{ out, (capacity < MAX_BYTES ? capacity : MAX_BYTES) - CRC_BYTES };
  Header h = {};
  w.put(&h, sizeof(h));  // uzupelniany na koncu

  size_t section = w.openSection();
  for (const BackupKey &k : BACKUP_KEYS) {
    if (nvs.isKey(k.name) && !exportKey(w, nvs, k)) {
      setWhat(report.what, k.name);
      return IMG_BAD_VALUE;
    }
  }
  w.closeSection(section, SEC_KEYS);

  section = w.openSection();
  char key[] = "team0";
  for (uint8_t i = 0; i < TEAM_SIZE; i++) {
    PetSlot s = {};
    key[4] = (char)('0' + i);
    if (team.occupied(i)) {
      const uint32_t uid = team.slot(i).uid;
      bool repeated = uid == team.activeUid();
      for (uint8_t k = 0; k < i; k++) repeated |= team.occupied(k) && team.slot(k).uid == uid;
      if (repeated) {
        report.duplicates++;
      } else {
        s = team.slot(i);
        h.teamCount++;
      }
    } else if (nvs.isKey(key)) {
      report.damagedTeam++;
    }
    w.put(&s, sizeof(s));
  }
  w.closeSection(section, SEC_TEAM);
  h.sections = 2;

  if (box.state() == PBX_OK || box.state() == PBX_BLANK) {
    section = w.openSection();
    for (uint16_t i = 0; i < PBX_CAPACITY; i++) {
      const PetSlot &s = box.at(i);
      if (petSlotEmpty(s)) continue;
      // po nieudanym przeniesieniu stworek moze lezec w dwoch miejscach; wygrywa aktywny i druzyna
      if (box.occupied(i) && (s.uid == team.activeUid() || team.hasUid(s.uid) || box.find(s.uid) != (int16_t)i)) {
        report.duplicates++;
        continue;
      }
      w.put(&s, sizeof(s));
      h.boxCount++;
    }
    w.closeSection(section, SEC_BOX);
    h.sections++;
    report.hasBox = true;
  }
  if (w.overflow) return IMG_TOO_BIG;

  memcpy(h.magic, MAGIC, sizeof(MAGIC));
  h.format = h.minReader = FORMAT;
  h.total = (uint32_t)(w.at + CRC_BYTES);
  h.headerBytes = sizeof(h);
  h.dexCount = DEX_COUNT;
  h.damagedTeam = report.damagedTeam;
  h.created = created;
  strncpy(h.fw, fw, sizeof(h.fw) - 1);
  h.activeSpecies = nvs.getShort("dexn", 0);
  memcpy(out, &h, sizeof(h));
  const uint32_t crc = crc32(out, w.at);
  memcpy(out + w.at, &crc, sizeof(crc));

  Info check;
  const Result r = parse(out, h.total, check);
  report.boxUnknown = check.boxUnknown;
  if (r == IMG_OK) report.bytes = h.total;
  else setWhat(report.what, check.what);
  return r;
}

}  // namespace backup_image
