#include "card_files_sd.h"
#include <SD_MMC.h>
#include "sdmon.h"

bool SdCardFiles::ready() { return sdReady; }
bool SdCardFiles::makeDir(const char *path) { return SD_MMC.exists(path) || SD_MMC.mkdir(path); }
bool SdCardFiles::rename(const char *from, const char *to) { return SD_MMC.rename(from, to); }
bool SdCardFiles::remove(const char *path) { return SD_MMC.exists(path) && SD_MMC.remove(path); }

size_t SdCardFiles::read(const char *path, uint8_t *out, size_t capacity) {
  if (!SD_MMC.exists(path)) return 0;
  File f = SD_MMC.open(path, FILE_READ);
  const size_t n = f ? f.size() : 0;
  return n && n <= capacity && f.read(out, n) == n ? n : 0;
}

bool SdCardFiles::write(const char *path, const uint8_t *data, size_t n) {
  File f = SD_MMC.open(path, FILE_WRITE);
  if (!f) return false;
  const bool ok = f.write(data, n) == n;
  f.close();
  return ok;
}
