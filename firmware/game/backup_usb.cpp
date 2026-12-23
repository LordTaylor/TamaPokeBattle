#include "backup_usb.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

using namespace backup_image;

namespace backup_usb {
static const char ALPHABET[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

size_t encode64(const uint8_t *data, size_t n, char *out) {
  char *p = out;
  for (size_t i = 0; i < n; i += 3) {
    const uint8_t left = n - i < 3 ? (uint8_t)(n - i) : 3;
    const uint32_t v = (uint32_t)data[i] << 16 | (left > 1 ? data[i + 1] << 8 : 0) | (left > 2 ? data[i + 2] : 0);
    *p++ = ALPHABET[v >> 18];
    *p++ = ALPHABET[(v >> 12) & 63];
    *p++ = left > 1 ? ALPHABET[(v >> 6) & 63] : '=';
    *p++ = left > 2 ? ALPHABET[v & 63] : '=';
  }
  *p = 0;
  return (size_t)(p - out);
}

bool decode64(const char *text, uint8_t *out, size_t capacity, size_t &n) {
  const size_t length = strlen(text);
  n = 0;
  if (!length || length % 4) return false;
  const uint8_t pad = text[length - 1] != '=' ? 0 : text[length - 2] != '=' ? 1 : 2;
  if (length / 4 * 3 - pad > capacity) return false;
  uint32_t v = 0;
  for (size_t i = 0; i < length; i++) {
    const bool padding = i >= length - pad;
    const char *at = padding ? ALPHABET : strchr(ALPHABET, text[i]);
    if (!at) return false;
    v = v << 6 | (uint32_t)(at - ALPHABET);
    if (i % 4 != 3) continue;
    const uint8_t keep = i + 1 == length ? 3 - pad : 3;
    for (uint8_t k = 0; k < keep; k++) out[n++] = (uint8_t)(v >> (16 - 8 * k));
    v = 0;
  }
  return true;
}
}  // namespace backup_usb

namespace {
const char *imageError(Result r) {
  switch (r) {
    case IMG_NOT_BACKUP: return "not-backup";
    case IMG_NEWER: return "newer";
    case IMG_BAD_VALUE: return "bad-value";
    case IMG_MISSING: return "missing";
    case IMG_DUPLICATE: return "duplicate";
    case IMG_TOO_BIG: return "too-big";
    default: return "damaged";
  }
}

const char *stageError(BackupStore::Stage result) {
  switch (result) {
    case BackupStore::ST_OK: return nullptr;
    case BackupStore::ST_PENDING: return "pending";
    case BackupStore::ST_NO_FLASH: return "no-flash";
    case BackupStore::ST_BOX_LOCKED: return "box-locked";
    case BackupStore::ST_RAW_IN_USE: return "raw-in-use";
    case BackupStore::ST_NO_UNDO: return "no-undo";
    case BackupStore::ST_WRITE_FAILED: break;
  }
  return "write-failed";
}

// Kolejna liczba z argumentow; false = brak albo cos innego niz liczba
bool number(const char *&at, uint32_t &value, int base = 10) {
  while (*at == ' ') at++;
  if (!isxdigit((unsigned char)*at)) return false;
  char *end;
  value = (uint32_t)strtoul(at, &end, base);
  if (end == at || (*end && *end != ' ')) return false;
  at = end;
  return true;
}

// Bufor roboczy na czas jednego polecenia
struct Scratch {
  const BackupUsb::Platform &os;
  uint8_t *data;
  explicit Scratch(const BackupUsb::Platform &os) : os(os), data(os.allocate(MAX_BYTES)) {}
  ~Scratch() { if (data) os.release(data); }
  Scratch(const Scratch &) = delete;
};
}  // namespace

bool BackupUsb::open() {
  if (!buffer) buffer = os.allocate(MAX_BYTES);
  bytes = received = 0;
  return buffer != nullptr;
}

void BackupUsb::close() {
  if (buffer) os.release(buffer);
  buffer = nullptr;
  bytes = received = 0;
}

void BackupUsb::tick(uint32_t ms) {
  // ze znakiem: petla gry czyta zegar przed poleceniem, wiec ms bywa minimalnie starszy niz lastUse
  if (buffer && (int32_t)(ms - lastUse) > (int32_t)IDLE_MS) close();
}

BackupUsb::Result BackupUsb::error(const char *why, const char *what) {
  char line[64];
  snprintf(line, sizeof(line), "BK ERR %s%s%s", why, *what ? " " : "", what);
  os.send(line);
  return HANDLED;
}

const char *BackupUsb::blocked() const {
  if (failed) return "restore-failed";
  if (store.phase() != BackupStore::IDLE) return "pending";
  if (team.journalPending()) return "journal";
  return os.busy();
}

BackupUsb::Result BackupUsb::handle(const char *line, uint32_t ms) {
  if (strncmp(line, "BK", 2)) return NOT_MINE;
  char name[12] = "";
  const char *args = line;
  size_t n = 0;
  while (*args && *args != ' ') {
    if (n + 1 < sizeof(name)) name[n++] = *args;
    args++;
  }
  while (*args == ' ') args++;
  lastUse = ms;
  if (!strcmp(name, "BKINFO")) return info(args);
  if (!strcmp(name, "BKGET")) return get(args);
  if (!strcmp(name, "BKREAD")) return read(args);
  if (!strcmp(name, "BKEND")) {
    close();
    os.send("BK END ok");
    return HANDLED;
  }
  if (!strcmp(name, "BKRETRY") && failed) {
    os.send("BK RETRY ok");
    return RESTART;
  }
  if (failed) return error("restore-failed");
  if (!strcmp(name, "BKPUT")) return put(args);
  if (!strcmp(name, "BKWRITE")) return write(args);
  if (!strcmp(name, "BKCHECK")) return restore(args, false);
  if (!strcmp(name, "BKCOMMIT")) return restore(args, true);
  if (!strcmp(name, "BKUNDO")) return undo(args);
  return error("unknown");
}

BackupUsb::Result BackupUsb::info(const char *args) {
  static const char *const LAST[] = { "none", "applied", "rolled-back" };
  static const char *const BOX[] = { "ok", "blank", "corrupt", "foreign", "nopart", "newer" };
  uint32_t nonce = 0;
  number(args, nonce);
  const char *why = blocked();
  const bool boxLocked = box.state() == PBX_NOPART || box.state() == PBX_NEWER;
  char line[240];
  if (failed) {
    snprintf(line, sizeof(line), "BK INFO n=%lu proto=1 fw=%s state=restore-failed", (unsigned long)nonce, os.firmware);
  } else {
    snprintf(line, sizeof(line), "BK INFO n=%lu proto=1 fw=%s state=%s import=%s active=%d team=%u box=%u boxstate=%s last=%s max=%u",
             (unsigned long)nonce, os.firmware, why ? why : "ready", why ? why : boxLocked ? "box-locked" : "ready",
             (int)pet.speciesId, (unsigned)team.count(), (unsigned)box.count(), BOX[box.state()], LAST[store.last()],
             (unsigned)MAX_BYTES);
  }
  os.send(line);
  return HANDLED;
}

BackupUsb::Result BackupUsb::get(const char *args) {
  const bool previous = !strcmp(args, "PREV"), next = !strcmp(args, "NEXT");
  if (*args && !previous && !next) return error("args");
  char line[160];
  if (previous || next) {
    if (!open()) return error("memory");
    Info stored;
    bytes = store.load(previous ? BackupStore::PREVIOUS : BackupStore::TARGET, buffer, stored);
    if (!bytes) {
      close();
      return error("no-image");
    }
    received = bytes;
    snprintf(line, sizeof(line), "BK GET bytes=%u crc=%08lx", (unsigned)bytes, (unsigned long)imageId(buffer, bytes));
    os.send(line);
    return HANDLED;
  }
  const char *why = blocked();
  if (why) return error("busy", why);
  if (!open()) return error("memory");
  pet.persist();
  BuildReport report;
  const ::Result r = build(nvs, team, box, os.firmware, os.now(), buffer, MAX_BYTES, report);
  if (r != IMG_OK) {
    close();
    return error(imageError(r), report.what);
  }
  received = bytes = report.bytes;
  snprintf(line, sizeof(line), "BK GET bytes=%u crc=%08lx hasbox=%d damaged=%u duplicates=%u unknown=%u", (unsigned)bytes,
           (unsigned long)imageId(buffer, bytes), report.hasBox, report.damagedTeam, report.duplicates, report.boxUnknown);
  os.send(line);
  return HANDLED;
}

BackupUsb::Result BackupUsb::read(const char *args) {
  uint32_t from, count;
  if (!number(args, from) || !number(args, count) || !count || count > CHUNK_BYTES) return error("args");
  if (!buffer || received != bytes || from > bytes || count > bytes - from) return error("range");
  static char line[40 + (CHUNK_BYTES + 2) / 3 * 4 + 1];  // za duzy na stos petli gry
  const int head = snprintf(line, 40, "BK DATA %lu %lu %08lx ", (unsigned long)from, (unsigned long)count,
                            (unsigned long)crc32(buffer + from, count));
  backup_usb::encode64(buffer + from, count, line + head);
  os.send(line);
  return HANDLED;
}

BackupUsb::Result BackupUsb::put(const char *args) {
  uint32_t size, crc;
  if (!number(args, size) || !number(args, crc, 16)) return error("args");
  if (!size || size > MAX_BYTES) return error("too-big");
  if (!open()) return error("memory");
  bytes = size;
  wantCrc = crc;
  os.send("BK PUT ok");
  return HANDLED;
}

BackupUsb::Result BackupUsb::write(const char *args) {
  uint32_t from, crc;
  if (!number(args, from) || !number(args, crc, 16)) return error("args");
  while (*args == ' ') args++;
  if (!buffer || !bytes) return error("no-file");
  if (from > received) return error("gap");  // wczesniejszy kawalek zaginal
  static uint8_t chunk[CHUNK_BYTES];
  size_t n;
  if (!backup_usb::decode64(args, chunk, sizeof(chunk), n) || crc32(chunk, n) != crc) return error("chunk");
  if (n > bytes - from) return error("range");
  memcpy(buffer + from, chunk, n);
  if (from + n > received) received = from + n;
  char line[40];
  snprintf(line, sizeof(line), "BK WRITE %lu", (unsigned long)received);
  os.send(line);
  return HANDLED;
}

// Wspolna droga BKCHECK i BKCOMMIT: to, co widac w podsumowaniu, jest dokladnie tym, co zostanie zapisane.
BackupUsb::Result BackupUsb::restore(const char *args, bool commit) {
  uint32_t confirmed = 0;
  if (commit && !number(args, confirmed, 16)) return error("args");
  if (!buffer || !bytes) return error("no-file");
  if (received != bytes) return error("incomplete");
  if (imageId(buffer, bytes) != wantCrc || (commit && confirmed != wantCrc)) return error("crc");
  const char *why = blocked();
  if (why) return error("busy", why);
  Scratch target(os);
  if (!target.data) return error("memory");
  Info file;
  PrepareReport report;
  why = makeTarget(buffer, bytes, file, target.data, report);
  if (why) return error(why, file.what);
  if (commit) return finish(commitTarget(target.data, report.bytes));

  Info after;
  parse(target.data, report.bytes, after);
  char line[240];
  snprintf(line, sizeof(line),
           "BK CHECK crc=%08lx created=%lu fw=%s active=%d team=%u box=%u unknown=%u damaged=%u boxkept=%d displaced=%u "
           "now_active=%d now_team=%u now_box=%u",
           (unsigned long)wantCrc, (unsigned long)file.header.created, file.header.fw, file.header.activeSpecies,
           file.header.teamCount, after.header.boxCount, after.boxUnknown, file.header.damagedTeam, report.boxKept,
           report.displaced, (int)pet.speciesId, (unsigned)team.count(), (unsigned)box.count());
  os.send(line);
  return HANDLED;
}

// Plik -> obraz gotowy do wpisania. nullptr = udalo sie
const char *BackupUsb::makeTarget(const uint8_t *data, size_t n, Info &file, uint8_t *out, PrepareReport &report) {
  if (box.state() == PBX_NOPART || box.state() == PBX_NEWER) return "box-locked";
  const ::Result r = parse(data, n, file);
  if (r != IMG_OK) return imageError(r);
  PetSlot active;
  if (!pet.isEgg()) active = pet.snapshot();
  switch (prepare(file, pet.isEgg() ? nullptr : &active, team, box, os.now(), out, MAX_BYTES, report)) {
    case PREP_OK: break;
    case PREP_BOX_FULL: return "box-full";
    case PREP_BOX_LOCKED: return "box-locked";
    case PREP_FAILED: return "prepare";
  }
  return os.freeEntries() < MIN_FREE_ENTRIES ? "nvs-full" : nullptr;
}

const char *BackupUsb::commitTarget(const uint8_t *target, size_t n) {
  Scratch current(os);
  if (!current.data) return "memory";
  os.restoring();
  pet.persist();
  const size_t currentBytes = snapshot(nvs, box, os.firmware, os.now(), current.data, MAX_BYTES);
  return currentBytes ? stageError(store.commit(target, n, current.data, currentBytes)) : "snapshot";
}

size_t BackupUsb::buildFile(uint8_t *out) {
  if (blocked()) return 0;
  pet.persist();
  BuildReport report;
  return build(nvs, team, box, os.firmware, os.now(), out, MAX_BYTES, report) == IMG_OK ? report.bytes : 0;
}

const char *BackupUsb::restoreFile(const uint8_t *data, size_t n) {
  if (blocked()) return "busy";
  Scratch target(os);
  if (!target.data) return "memory";
  Info file;
  PrepareReport report;
  const char *why = makeTarget(data, n, file, target.data, report);
  return why ? why : commitTarget(target.data, report.bytes);
}

BackupUsb::Result BackupUsb::undo(const char *args) {
  const char *why = blocked();
  if (why) return error("busy", why);
  Scratch image(os);
  if (!image.data) return error("memory");
  Info before;
  const size_t n = store.load(BackupStore::PREVIOUS, image.data, before);
  if (!n) return error("no-undo");
  const uint32_t crc = imageId(image.data, n);
  if (!*args) {
    char line[200];
    snprintf(line, sizeof(line), "BK UNDO crc=%08lx created=%lu active=%d team=%u box=%u rawbox=%d now_active=%d now_team=%u now_box=%u",
             (unsigned long)crc, (unsigned long)before.header.created, before.header.activeSpecies, before.header.teamCount,
             before.header.boxCount, (before.header.kind & KIND_BOX_RAW) != 0, (int)pet.speciesId, (unsigned)team.count(),
             (unsigned)box.count());
    os.send(line);
    return HANDLED;
  }
  uint32_t confirmed;
  if (!number(args, confirmed, 16)) return error("args");
  if (confirmed != crc) return error("crc");
  if (os.freeEntries() < MIN_FREE_ENTRIES) return error("nvs-full");
  os.restoring();
  pet.persist();
  const size_t currentBytes = snapshot(nvs, box, os.firmware, os.now(), image.data, MAX_BYTES);
  if (!currentBytes) return error("snapshot");
  return finish(stageError(store.commitUndo(image.data, currentBytes)));
}

BackupUsb::Result BackupUsb::finish(const char *why) {
  if (why) return error(why);
  os.send("BK COMMIT ok");
  return RESTART;
}
