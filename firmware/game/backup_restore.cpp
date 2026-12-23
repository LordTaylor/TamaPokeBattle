#include "backup_restore.h"
#include "backup_codec.h"
#include <string.h>

namespace backup_image {

namespace {
uint8_t atMost(uint8_t v, uint8_t top) { return v > top ? top : v; }
uint8_t gene(uint8_t v) { return v < 90 ? 90 : atMost(v, 110); }

bool inTeam(const Info &file, uint32_t uid) {
  for (uint8_t i = 0; i < TEAM_SIZE; i++)
    if (slotAt(file.team, i).uid == uid) return true;
  return false;
}

// Dopisuje rekordy sekcji Pokeboksu; ten sam stworek trafia do niej raz.
struct BoxWriter {
  Writer &w;
  const Info &file;
  uint32_t activeUid;
  size_t start;
  uint16_t count = 0;
  bool full = false;

  bool present(uint32_t uid) const {
    if (uid == activeUid || inTeam(file, uid)) return true;
    for (uint16_t i = 0; i < count; i++)
      if (slotAt(w.out + start, i).uid == uid) return true;
    return false;
  }
  bool add(const PetSlot &s) {
    if (petSlotEmpty(s)) return false;
    const bool valid = petSlotValid(s, DEX_COUNT);
    if (valid && present(s.uid)) return false;
    if (count >= PBX_CAPACITY) {
      full = true;
      return false;
    }
    const PetSlot clean = valid ? sanitized(s) : s;  // nieznane rekordy zostaja bajt w bajt
    w.put(&clean, sizeof(clean));
    if (!w.overflow) count++;
    return !w.overflow;
  }
};

bool sameValue(Preferences &nvs, const BackupKey &k, const KeyRecord &r) {
  if (!nvs.isKey(k.name)) return false;
  if (k.type == BK_BLOB) {
    uint8_t now[BACKUP_BLOB_MAX];
    return r.length <= sizeof(now) && nvs.getBytesLength(k.name) == r.length &&
           nvs.getBytes(k.name, now, r.length) == r.length && memcmp(now, r.data, r.length) == 0;
  }
  if (k.type == BK_STR) {
    char now[33];
    memset(now, 1, sizeof(now));  // nieudany odczyt nie rusza bufora
    nvs.getString(k.name, now, sizeof(now));
    return r.length < sizeof(now) && memcmp(now, r.data, r.length) == 0 && now[r.length] == 0;
  }
  const int64_t v = readNumber(k.type, r.data);
  return loadNumber(nvs, k, 0) == v && loadNumber(nvs, k, 1) == v;
}

void storeValue(Preferences &nvs, const BackupKey &k, const KeyRecord &r) {
  const int64_t v = readNumber(k.type, r.data);
  switch (k.type) {
    case BK_BOOL: nvs.putBool(k.name, v != 0); break;
    case BK_U8: nvs.putUChar(k.name, (uint8_t)v); break;
    case BK_U16: nvs.putUShort(k.name, (uint16_t)v); break;
    case BK_I16: nvs.putShort(k.name, (int16_t)v); break;
    case BK_U32: nvs.putUInt(k.name, (uint32_t)v); break;
    case BK_BLOB: nvs.putBytes(k.name, r.data, r.length); break;
    case BK_STR: {
      char text[33] = "";
      if (r.length >= sizeof(text)) return;
      memcpy(text, r.data, r.length);
      nvs.putString(k.name, text);  // dla pustego tekstu zwraca 0 takze po sukcesie: rozstrzyga odczyt
      break;
    }
  }
}

bool dropKey(Preferences &nvs, const char *name) {
  if (nvs.isKey(name)) nvs.remove(name);
  return !nvs.isKey(name);
}

bool applyKey(Preferences &nvs, const BackupKey &k, const Info &image) {
  KeyRecord r;
  if (!findRecord(image, k.name, r)) return dropKey(nvs, k.name);
  const uint8_t bytes = numberBytes(k.type);
  if (r.type != k.type || (bytes && r.length != bytes)) return false;
  if (sameValue(nvs, k, r)) return true;  // bez zbednego zuzycia flash
  storeValue(nvs, k, r);
  if (sameValue(nvs, k, r)) return true;
  // klucz mogl istniec z innym typem; po zaniku zasilania w tym miejscu cale wpisywanie rusza od nowa
  if (!dropKey(nvs, k.name)) return false;
  storeValue(nvs, k, r);
  return sameValue(nvs, k, r);
}

// Slot, ktorego gra nie umie odczytac: zrzut przechowuje jego bajty pod nazwa klucza
BackupKey rawSlotKey(uint8_t i) {
  return { PetTeam::storedKey(i), BK_BLOB, 1, 256, BK_REJECT, false };
}

bool applySlot(Preferences &nvs, uint8_t i, const Info &image) {
  const PetSlot want = slotAt(image.team, i);
  KeyRecord raw;
  if ((image.header.kind & KIND_SNAPSHOT) && findRecord(image, PetTeam::storedKey(i), raw)) return applyKey(nvs, rawSlotKey(i), image);
  if (petSlotEmpty(want)) return PetTeam::clearStored(nvs, i);
  const auto same = [&] {
    PetSlot now;
    return PetTeam::readStored(nvs, i, now) == PetTeam::SLOT_READ && memcmp(&want, &now, sizeof(want)) == 0;
  };
  if (same()) return true;
  PetTeam::writeStored(nvs, i, want);
  return same();
}
}  // namespace

PetSlot sanitized(PetSlot s) {
  s.fullness = atMost(s.fullness, 100);
  s.joy = atMost(s.joy, 100);
  s.energy = atMost(s.energy, 100);
  s.hygiene = atMost(s.hygiene, 100);
  s.poops = atMost(s.poops, 3);
  s.weight = atMost(s.weight, 100);
  s.bond = atMost(s.bond, 100);
  s.geneAtk = gene(s.geneAtk);
  s.geneDef = gene(s.geneDef);
  s.geneSpe = gene(s.geneSpe);
  s.trAtk = atMost(s.trAtk, 100);
  s.trDef = atMost(s.trDef, 100);
  s.trSpe = atMost(s.trSpe, 100);
  if (s.ageMinutes > 0x7FFFFFFF) s.ageMinutes = 0x7FFFFFFF;
  s.nick[sizeof(s.nick) - 1] = 0;
  return s;
}

size_t snapshot(Preferences &nvs, const Pokebox &box, const char *fw, uint32_t created, uint8_t *out, size_t capacity) {
  if (box.state() == PBX_NOPART || box.state() == PBX_NEWER) return 0;
  Writer w = startImage(out, capacity);
  Header h = {};
  h.kind = KIND_SNAPSHOT;
  h.activeSpecies = nvs.getShort("dexn", 0);

  size_t section = w.openSection();
  for (const BackupKey &k : BACKUP_KEYS)
    if (nvs.isKey(k.name)) exportKey(w, nvs, k);  // nieczytelnego klucza i tak nie da sie odtworzyc
  for (uint8_t i = 0; i < TEAM_SIZE; i++) {
    PetSlot s;
    const auto state = PetTeam::readStored(nvs, i, s);
    if (state == PetTeam::SLOT_BAD_SIZE || state == PetTeam::SLOT_DAMAGED) exportKey(w, nvs, rawSlotKey(i));
  }
  w.closeSection(section, SEC_KEYS);

  section = w.openSection();
  for (uint8_t i = 0; i < TEAM_SIZE; i++) {
    PetSlot s;
    if (PetTeam::readStored(nvs, i, s) == PetTeam::SLOT_READ) h.teamCount++;
    w.put(&s, sizeof(s));
  }
  w.closeSection(section, SEC_TEAM);
  h.sections = 2;

  if (box.writable()) {
    section = w.openSection();
    for (uint16_t i = 0; i < PBX_CAPACITY; i++) {
      if (petSlotEmpty(box.at(i))) continue;
      w.put(&box.at(i), sizeof(PetSlot));
      h.boxCount++;
    }
    w.closeSection(section, SEC_BOX);
    h.sections++;
  } else {
    h.kind |= KIND_BOX_RAW;
  }
  return finishImage(w, h, fw, created);
}

Prepare prepare(const Info &file, const PetSlot *active, const PetTeam &team, const Pokebox &box, uint32_t now,
                uint8_t *out, size_t capacity, PrepareReport &report) {
  report = PrepareReport{};
  Writer w = startImage(out, capacity);
  Header h = {};
  h.activeSpecies = file.header.activeSpecies;
  uint32_t activeUid = 0;
  int64_t minutes = 0;  // dlugosc trwajacej wyprawy
  for (const BackupKey &k : BACKUP_KEYS) {
    Value v;
    if (!find(file, k, v)) continue;
    if (!strcmp(k.name, "uid") && h.activeSpecies >= 1) activeUid = (uint32_t)v.num;
    if (!strcmp(k.name, "exmins")) minutes = v.num;
  }

  size_t section = w.openSection();
  for (const BackupKey &k : BACKUP_KEYS) {
    Value v;
    if (!find(file, k, v)) continue;
    if (k.type == BK_STR || k.type == BK_BLOB) {
      putKey(w, k, v.data, v.length);
      continue;
    }
    if (!strcmp(k.name, "exend") && now) {  // plytka z innym zegarem zablokowalaby stworka na miesiace
      const int64_t latest = (int64_t)now + (minutes ? minutes : 0xFF) * 60;
      if (v.num > latest) v.num = latest;
    }
    putNumber(w, k, v.num);
  }
  w.closeSection(section, SEC_KEYS);

  section = w.openSection();
  for (uint8_t i = 0; i < TEAM_SIZE; i++) {
    PetSlot s = slotAt(file.team, i);
    if (!petSlotEmpty(s)) {
      s = sanitized(s);
      h.teamCount++;
    }
    w.put(&s, sizeof(s));
  }
  w.closeSection(section, SEC_TEAM);

  report.boxKept = !file.hasBox;
  if (report.boxKept && !box.writable()) return PREP_BOX_LOCKED;
  section = w.openSection();
  BoxWriter records{ w, file, activeUid, w.at };
  if (file.hasBox) {
    for (uint16_t i = 0; i < file.header.boxCount; i++) records.add(slotAt(file.box, i));
  } else {
    for (uint16_t i = 0; i < PBX_CAPACITY; i++) records.add(box.at(i));
    if (active && records.add(*active)) report.displaced++;
    for (uint8_t i = 0; i < TEAM_SIZE; i++)
      if (records.add(team.slot(i))) report.displaced++;
  }
  if (records.full) return PREP_BOX_FULL;
  h.boxCount = records.count;
  w.closeSection(section, SEC_BOX);
  h.sections = 3;

  report.bytes = finishImage(w, h, file.header.fw, file.header.created);
  Info check;
  if (report.bytes && parse(out, report.bytes, check) == IMG_OK) return PREP_OK;
  report.bytes = 0;
  return PREP_FAILED;
}

bool applyKeys(Preferences &nvs, const Info &image) {
  if (!image.keys || !image.team) return false;
  bool ok = true;
  // najpierw usuwanie: robi miejsce w NVS
  for (const BackupKey &k : BACKUP_KEYS) {
    KeyRecord r;
    if (!findRecord(image, k.name, r)) ok &= dropKey(nvs, k.name);
  }
  ok &= dropKey(nvs, "seen");  // bez glodu za czas od zrobienia kopii
  for (const BackupKey &k : BACKUP_KEYS) ok = ok && applyKey(nvs, k, image);
  for (uint8_t i = 0; i < TEAM_SIZE; i++) ok = ok && applySlot(nvs, i, image);
  return ok;
}

}  // namespace backup_image
