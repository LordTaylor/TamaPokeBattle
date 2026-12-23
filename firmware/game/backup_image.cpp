#include "backup_codec.h"
#include <string.h>

namespace backup_image {

namespace {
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

PetSlot slotAt(const uint8_t *records, uint16_t index) {
  PetSlot s;
  memcpy(&s, records + (size_t)index * sizeof(s), sizeof(s));  // obraz nie jest wyrownany
  return s;
}

bool find(const Info &info, const BackupKey &key, Value &value) {
  KeyRecord r;
  return findRecord(info, key.name, r) && decode(key, r, value);
}

// Naglowek, sumy i podzial na sekcje, bez ocen wartosci
static Result parseStructure(const uint8_t *data, size_t length, Info &info) {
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
  return parseSections(data, end, info);
}

Result parseStored(const uint8_t *data, size_t length, Info &info) {
  const Result r = parseStructure(data, length, info);
  if (r != IMG_OK) return r;
  KeyRecord key;
  for (size_t at = 0; at < info.keysBytes;)
    if (!nextKey(info.keys, info.keysBytes, at, key)) return IMG_DAMAGED;
  return IMG_OK;
}

Result parse(const uint8_t *data, size_t length, Info &info) {
  Result r = parseStructure(data, length, info);
  if (r == IMG_OK) r = parseKeys(info);
  if (r == IMG_OK) r = parseCreatures(info);
  if (r == IMG_OK) info.what[0] = 0;
  return r;
}

Result build(Preferences &nvs, const PetTeam &team, const Pokebox &box, const char *fw, uint32_t created,
             uint8_t *out, size_t capacity, BuildReport &report) {
  report = BuildReport{};
  Writer w = startImage(out, capacity);
  if (w.overflow) return IMG_TOO_BIG;
  Header h = {};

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
  h.damagedTeam = report.damagedTeam;
  h.activeSpecies = nvs.getShort("dexn", 0);
  if (!finishImage(w, h, fw, created)) return IMG_TOO_BIG;

  Info check;
  const Result r = parse(out, h.total, check);
  report.boxUnknown = check.boxUnknown;
  if (r == IMG_OK) report.bytes = h.total;
  else setWhat(report.what, check.what);
  return r;
}

}  // namespace backup_image
