#include "backup_store.h"
#include "backup_codec.h"
#include "backup_restore.h"
#include <stddef.h>
#include <string.h>

using namespace backup_image;

namespace {
const char *const JOURNAL_KEY = "job";
constexpr uint32_t RAW_AT = 2 * BackupStore::AREA_BYTES;

// CRC obszaru flash czytanego kawalkami
bool flashCrc(PokeboxFlash &flash, uint32_t at, size_t bytes, uint32_t &crc) {
  uint8_t chunk[256];
  crc = 0;
  for (size_t done = 0; done < bytes; done += sizeof(chunk)) {
    const size_t n = bytes - done < sizeof(chunk) ? bytes - done : sizeof(chunk);
    if (!flash.read(at + done, chunk, n)) return false;
    crc = crc32(chunk, n, crc);
  }
  return true;
}
}  // namespace

void BackupStore::begin() {
  j = Journal{};
  if (!journal.isKey(JOURNAL_KEY)) return;
  uint8_t raw[64] = {};
  const size_t n = journal.getBytesLength(JOURNAL_KEY);
  const bool read = n >= 2 && n <= sizeof(raw) && journal.getBytes(JOURNAL_KEY, raw, n) == n;
  Journal got;
  memcpy(&got, raw, sizeof(got));
  if (read && n == sizeof(got) && got.version == VERSION && got.phase <= ROLLBACK && got.target <= 1 &&
      got.check == crc32(&got, offsetof(Journal, check))) {
    j = got;
    return;
  }
  // Dziennik z innej wersji gry: bez pracy w toku nie przeszkadza (tracimy tylko cofniecie), ale rozpoczetej
  // pracy nie wolno zignorowac, bo zapis moze byc mieszanka. Wersja i faza sa zawsze dwoma pierwszymi bajtami.
  if (!read || raw[0] == VERSION || raw[1] != IDLE) j.phase = UNREADABLE;
}

// Rozstrzyga odczyt: zapis zgloszony jako nieudany mogl sie jednak utrwalic.
bool BackupStore::save(Journal next) {
  next.version = VERSION;
  next.check = crc32(&next, offsetof(Journal, check));
  journal.putBytes(JOURNAL_KEY, &next, sizeof(next));
  begin();
  return memcmp(&j, &next, sizeof(j)) == 0;
}

size_t BackupStore::load(Which which, uint8_t *buffer, Info &info) {
  const uint8_t i = which == TARGET ? j.target : 1 - j.target;
  const uint32_t n = j.bytes[i];
  if (!stage.present() || !buffer || !n || n > MAX_BYTES || !stage.read(i * AREA_BYTES, buffer, n)) return 0;
  if (imageId(buffer, n) != j.crc[i] || parseStored(buffer, n, info) != IMG_OK) return 0;
  uint32_t raw;
  if ((info.header.kind & KIND_BOX_RAW) && (!flashCrc(stage, RAW_AT, PBX_FLASH_BYTES, raw) || raw != j.rawCrc)) return 0;
  return n;
}

bool BackupStore::writeImage(uint8_t index, const uint8_t *data, size_t bytes) {
  uint32_t got;
  const uint32_t at = index * AREA_BYTES;
  return bytes > CRC_BYTES && bytes <= MAX_BYTES && stage.erase(at, AREA_BYTES) && stage.write(at, data, bytes) &&
         flashCrc(stage, at, bytes, got) && got == crc32(data, bytes) &&
         flashCrc(stage, at, bytes - CRC_BYTES, got) && got == imageId(data, bytes);
}

// Surowe bajty Pokeboksu w jedna albo druga strone
bool BackupStore::copyBox(bool toStage, uint32_t &crc) {
  PokeboxFlash &from = toStage ? boxFlash : stage, &to = toStage ? stage : boxFlash;
  const uint32_t fromAt = toStage ? 0 : RAW_AT, toAt = toStage ? RAW_AT : 0;
  uint32_t copied;
  uint8_t chunk[256];
  if (!flashCrc(from, fromAt, PBX_FLASH_BYTES, crc) || !to.erase(toAt, PBX_FLASH_BYTES)) return false;
  for (uint32_t at = 0; at < PBX_FLASH_BYTES; at += sizeof(chunk))
    if (!from.read(fromAt + at, chunk, sizeof(chunk)) || !to.write(toAt + at, chunk, sizeof(chunk))) return false;
  return flashCrc(to, toAt, PBX_FLASH_BYTES, copied) && copied == crc;
}

BackupStore::Stage BackupStore::decide(Journal next) {
  next.phase = APPLY;
  next.last = LAST_NONE;
  if (save(next)) return ST_OK;
  return ST_WRITE_FAILED;
}

BackupStore::Stage BackupStore::commit(const uint8_t *target, size_t targetBytes, const uint8_t *current, size_t currentBytes) {
  if (j.phase != IDLE) return ST_PENDING;
  if (!stage.present()) return ST_NO_FLASH;
  if (!box.writable() && !boxDamaged()) return ST_BOX_LOCKED;
  Journal next = {};
  next.target = 1 - j.target;
  const uint8_t previous = j.target;
  if (boxDamaged() && !copyBox(true, next.rawCrc)) return ST_WRITE_FAILED;
  if (!writeImage(previous, current, currentBytes) || !writeImage(next.target, target, targetBytes)) return ST_WRITE_FAILED;
  next.bytes[previous] = (uint32_t)currentBytes;
  next.crc[previous] = imageId(current, currentBytes);
  next.bytes[next.target] = (uint32_t)targetBytes;
  next.crc[next.target] = imageId(target, targetBytes);
  return decide(next);
}

BackupStore::Stage BackupStore::commitUndo(const uint8_t *current, size_t currentBytes) {
  if (j.phase != IDLE) return ST_PENDING;
  if (!stage.present()) return ST_NO_FLASH;
  if (!box.writable() && !boxDamaged()) return ST_BOX_LOCKED;
  Journal next = j;
  const uint8_t wanted = 1 - j.target;
  Header h = {};
  uint32_t got;
  if (j.bytes[wanted] <= CRC_BYTES || !flashCrc(stage, wanted * AREA_BYTES, j.bytes[wanted] - CRC_BYTES, got) || got != j.crc[wanted] ||
      !stage.read(wanted * AREA_BYTES, &h, sizeof(h))) return ST_NO_UNDO;
  if (boxDamaged()) {
    if (h.kind & KIND_BOX_RAW) return ST_RAW_IN_USE;
    if (!copyBox(true, next.rawCrc)) return ST_WRITE_FAILED;
  }
  if (!writeImage(j.target, current, currentBytes)) return ST_WRITE_FAILED;  // obraz do cofniecia zostaje nietkniety
  next.bytes[j.target] = (uint32_t)currentBytes;
  next.crc[j.target] = imageId(current, currentBytes);
  next.target = wanted;
  return decide(next);
}

bool BackupStore::apply(Which which, uint8_t *buffer) {
  Info image;
  if (!load(which, buffer, image)) return false;
  if (image.header.kind & KIND_BOX_RAW) {
    uint32_t crc;
    if (!copyBox(false, crc) || crc != j.rawCrc) return false;
    if (!marker.getBool("init", false)) marker.putBool("init", true);  // bez niego uszkodzony udawalby pusty
    if (!marker.getBool("init", false)) return false;
  } else {
    box.begin();
    if (!image.hasBox || !box.replaceAll(image.box, image.header.boxCount)) return false;
  }
  return applyKeys(nvs, image);
}

bool BackupStore::applyRetrying(Which which, uint8_t *buffer) {
  for (uint8_t i = 0; i < ATTEMPTS; i++)
    if (apply(which, buffer)) return true;
  return false;
}

BackupStore::Boot BackupStore::runPending(uint8_t *buffer, bool crashed) {
  if (j.phase == IDLE) return BOOT_NOTHING;
  if (j.phase == UNREADABLE) return BOOT_FAILED;
  Journal next = j;
  next.phase = IDLE;
  if (j.phase == APPLY) {
    if (!crashed && applyRetrying(TARGET, buffer)) {
      next.last = LAST_APPLIED;
      // bez zamkniecia dziennika nastepny start wpisalby obraz jeszcze raz i skasowal postep
      return save(next) ? BOOT_RESTART : BOOT_FAILED;
    }
    Journal back = j;
    back.phase = ROLLBACK;
    if (!save(back)) return BOOT_FAILED;
  } else if (crashed) {
    return BOOT_FAILED;
  }
  if (!applyRetrying(PREVIOUS, buffer)) return BOOT_FAILED;
  next.last = LAST_ROLLED_BACK;
  next.bytes[0] = next.bytes[1] = 0;  // nie ma czego cofac
  return save(next) ? BOOT_RESTART : BOOT_FAILED;
}

bool BackupStore::clear() {
  if (journal.isKey(JOURNAL_KEY)) journal.remove(JOURNAL_KEY);
  begin();
  return !journal.isKey(JOURNAL_KEY) && (!stage.present() || stage.erase(0, STAGE_BYTES));
}
