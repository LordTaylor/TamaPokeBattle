#include "sdmon.h"
#include "pin_config.h"
#include "dex.h"
#include "thumb_format.h"
#include <FS.h>
#include <miniz.h>
#if __has_include("region_assets.h")
#include "region_assets.h"
#endif
#include <SD_MMC.h>

bool sdReady = false;
bool sdDirty = false;
SdThumbs thumbs;

// Keep the inflater off the ESP32 loop stack.
static uint8_t *inflateAsset(const uint8_t *packed,size_t bytes,size_t length) {
  if(!packed || !length || length>3*1024*1024) return nullptr;
  auto *state=(tinfl_decompressor *)ps_malloc(sizeof(tinfl_decompressor));
  uint8_t *out=(uint8_t *)ps_malloc(length);
  if(!state || !out) { free(state); free(out); return nullptr; }
  tinfl_init(state);
  size_t used=bytes,written=length;
  auto status=tinfl_decompress(state,packed,&used,out,out,&written,
      TINFL_FLAG_PARSE_ZLIB_HEADER|TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF);
  free(state);
  if(status!=TINFL_STATUS_DONE || written!=length || used!=bytes) { free(out); return nullptr; }
  return out;
}

static uint8_t *builtIn(unsigned index,uint32_t &size) {
#if __has_include("region_assets.h")
  static_assert(sizeof(regionParts)/sizeof(regionParts[0])==DEX_COUNT*2+1,"repack region assets");
  const auto &p=regionParts[index];
  size=p[2];
  return inflateAsset(regionData+p[0],p[1],size);
#else
  (void)index; (void)size;
  return nullptr;
#endif
}

static uint8_t *readBlob(const char *path,uint32_t &size) {
  File f=SD_MMC.open(path,FILE_READ);
  if(!f || f.size()<7 || f.size()>3*1024*1024) return nullptr;
  size=f.size();
  auto *buf=(uint8_t *)ps_malloc(size);
  if(buf && f.read(buf,size)!=size) { free(buf); return nullptr; }
  return buf;
}

static uint8_t *regionSprite(unsigned id,bool shiny,uint32_t &size) {
  File index=SD_MMC.open("/mons/r984.idx",FILE_READ);
  uint32_t p[4];
  if(!index || !index.seek(((id-396)*2+shiny)*sizeof p) ||
     index.read((uint8_t *)p,sizeof p)!=sizeof p || p[0]>99 || p[2]>3500000) return nullptr;
  char path[32];
  snprintf(path,sizeof path,"/mons/r984_%02u.bin",(unsigned)p[0]);
  File f=SD_MMC.open(path,FILE_READ);
  if(!f || !f.seek(p[1])) return nullptr;
  auto *buf=(uint8_t *)ps_malloc(p[2]);
  if(!buf) return nullptr;
  size=p[3];
  uint8_t *result=f.read(buf,p[2])==p[2]?inflateAsset(buf,p[2],size):nullptr;
  free(buf);
  return result;
}

bool PmdMon::load(uint16_t dexNum, bool shiny) {
  unload();
  if(!dexNum || dexNum>DEX_COUNT) return false;
  uint32_t size=0;
  if(sdReady && dexNum<=395) {
    char path[28];
    snprintf(path,sizeof path,"/mons/p%s%03u.bin",shiny?"s":"",dexNum);
    blob=readBlob(path,size);
    if(!blob && shiny) {
      snprintf(path,sizeof path,"/mons/p%03u.bin",dexNum);
      blob=readBlob(path,size);
    }
  } else if(sdReady) blob=regionSprite(dexNum,shiny,size);
  if(!blob) blob=builtIn(dexNum*2-1+shiny,size);
  if(!blob || size<7 || memcmp(blob,"TPK2",4)!=0) { unload(); return false; }

  uint8_t nActs = blob[4];
  memcpy(&palCount, blob + 5, 2);
  if (palCount > 256 || (uint32_t)7 + palCount * 2 > size) { unload(); return false; }
  memcpy(pal, blob + 7, palCount * 2);

  const uint8_t *p = blob + 7 + palCount * 2;
  const uint8_t *end = blob + size;
  for (uint8_t i = 0; i < nActs && p + 4 <= end; i++) {
    uint8_t id = p[0], w = p[1], h = p[2], nf = p[3];
    p += 4;
    if (id >= PMD_NACTS || nf > 24) { unload(); return false; }
    // valida que ms[] y los datos del frame caben en el blob (archivo truncado)
    uint32_t bytes = (uint32_t)nf * 2 + (uint32_t)w * h * nf;
    if (w == 0 || h == 0 || nf == 0 || p + bytes > end) { unload(); return false; }
    PmdAct &a = acts[id];
    a.w = w;
    a.h = h;
    a.frames = nf;
    for (uint8_t k = 0; k < nf; k++) {
      a.ms[k] = p[0] | (p[1] << 8);
      p += 2;
    }
    a.data = p;
    p += (uint32_t)w * h * nf;
    // fila mas baja con contenido en cualquier frame: anclar por los pies
    uint8_t base = 1;
    for (uint8_t f = 0; f < nf; f++) {
      const uint8_t *fr = a.data + (uint32_t)f * w * h;
      for (int r = h - 1; r >= 0; r--) {
        bool any = false;
        for (int c = 0; c < w && !any; c++)
          if (fr[r * w + c] != 0xFF) any = true;
        if (any) { if (r + 1 > base) base = r + 1; break; }
      }
    }
    a.base = base;
  }
  loaded = true;
  Serial.printf("PMD %u (%u KB)\n", dexNum, size / 1024);
  return true;
}

void PmdMon::unload() {
  if (blob) {
    free(blob);
    blob = nullptr;
  }
  for (auto &a : acts) {
    a.w = a.h = a.frames = a.base = 0;
    a.data = nullptr;
  }
  loaded = false;
}

bool SdThumbs::load() {
  unload();
  uint32_t size=0;
  uint16_t parsedCount=0;
  data=builtIn(0,size);
  if(!data && sdReady) data=readBlob("/mons/t984.bin",size);
  if(!data && sdReady) data=readBlob("/mons/thumbs.bin",size);
  if(!data || !validateThumbBlob(data,size,DEX_COUNT,&parsedCount)) {
    unload();
    return false;
  }
  dataSize = size;
  count = parsedCount;
  loaded = true;
  Serial.printf("miniaturas cargadas: %u (%u KB)\n", count, size / 1024);
  return true;
}

void SdThumbs::unload() {
  if (data) free(data);
  data = nullptr;
  dataSize = 0;
  count = 0;
  loaded = false;
}

const uint8_t *SdThumbs::get(int16_t dex) const {
  if (!loaded || dex < 1 || dex > count) return nullptr;
  uint32_t off;
  memcpy(&off, data + 6 + 4 * (dex - 1), 4);
  if (off > dataSize - 3) return nullptr;
  return data + off;
}

bool sdBegin() {
  SD_MMC.setPins(SDMMC_CLK, SDMMC_CMD, SDMMC_DATA);
  sdReady = SD_MMC.begin("/sdcard", true /* modo 1-bit */, false /* preserve existing assets on mount failure */);
  if (sdReady) {
    Serial.printf("SD montada: %llu MB\n", SD_MMC.cardSize() / (1024ULL * 1024ULL));
    SD_MMC.mkdir("/mons");
  } else {
    Serial.println("SD no detectada (el juego usa los sprites de flash)");
  }
  return sdReady;
}

bool SdMon::load(uint16_t dexNum, bool shiny) {
  unload();
  if (!sdReady) return false;

  char path[24];
  snprintf(path, sizeof(path), "/mons/%s%03u.bin", shiny ? "s" : "", dexNum);
  File f = SD_MMC.open(path, FILE_READ);
  if (!f && shiny) {  // sin variante shiny: usa la normal
    snprintf(path, sizeof(path), "/mons/%03u.bin", dexNum);
    f = SD_MMC.open(path, FILE_READ);
  }
  if (!f) {
    Serial.printf("no existe %s\n", path);
    return false;
  }

  char magic[4];
  uint16_t header[4];
  if (f.read((uint8_t *)magic, 4) != 4 || memcmp(magic, "TPK1", 4) != 0 ||
      f.read((uint8_t *)header, 8) != 8) {
    f.close();
    return false;
  }
  w = header[0];
  h = header[1];
  frames = header[2];
  frameMs = header[3];
  // acota dimensiones: evita size desbordado o absurdo con archivo corrupto
  if (f.read((uint8_t *)&palCount, 2) != 2 || palCount > 256 ||
      w == 0 || w > 256 || h == 0 || h > 256 || frames == 0 || frames > 64) {
    f.close();
    return false;
  }
  if (f.read((uint8_t *)pal, palCount * 2) != palCount * 2) {
    f.close();
    return false;
  }

  uint32_t size = (uint32_t)w * h * frames;
  data = (uint8_t *)ps_malloc(size);
  if (!data) {
    Serial.println("sin PSRAM para el sprite");
    f.close();
    return false;
  }
  uint32_t got = f.read(data, size);
  f.close();
  if (got != size) {
    Serial.printf("%s truncado (%u de %u)\n", path, got, size);
    unload();
    return false;
  }

  // zoom entero para que el bicho mida ~200 px de alto en pantalla
  scale = 200 / h;
  if (scale < 2) scale = 2;
  if (scale > 5) scale = 5;

  Serial.printf("cargado %s: %ux%u x%u frames @%ums, escala %u\n",
                path, w, h, frames, frameMs, scale);
  loaded = true;
  return true;
}

void SdMon::unload() {
  if (data) {
    free(data);
    data = nullptr;
  }
  loaded = false;
}

// ---------------------------------------------------------------------------
// Protocolo de carga por USB (para llenar la SD sin sacarla de la placa):
//   PUT <ruta> <bytes>\n  + datos crudos   -> "OK" ... "DONE"
//   LS\n                                   -> listado de /mons
// Usar con tools/send_sd.py
// ---------------------------------------------------------------------------

bool sdSerialCommand(const String &line) {
  if (line.startsWith("PUT ")) {
    int sp = line.lastIndexOf(' ');
    String path = line.substring(4, sp);
    uint32_t size = line.substring(sp + 1).toInt();
    if (!sdReady || size == 0 || size > 4 * 1024 * 1024) {
      Serial.println("ERR");
      return true;
    }
    if (!path.startsWith("/")) path = "/" + path;
    File f = SD_MMC.open(path, FILE_WRITE);
    if (!f) {
      Serial.println("ERR");
      return true;
    }
    Serial.println("OK");
    static uint8_t buf[2048];
    uint32_t remaining = size;
    Serial.setTimeout(5000);
    while (remaining > 0) {
      size_t want = remaining > sizeof(buf) ? sizeof(buf) : remaining;
      size_t n = Serial.readBytes(buf, want);
      if (n == 0) break;  // timeout
      f.write(buf, n);
      remaining -= n;
      Serial.println("#");  // ack: listo para el siguiente bloque
    }
    f.close();
    Serial.setTimeout(1000);
    sdDirty = (remaining == 0);
    Serial.println(remaining == 0 ? "DONE" : "ERR");
    return true;
  } else if (line == "LS") {
    Serial.setTxTimeoutMs(1500);
    File dir = SD_MMC.open("/mons");
    if (dir) {
      File e;
      while ((e = dir.openNextFile())) {
        Serial.printf("%s %u\n", e.name(), (uint32_t)e.size());
        e.close();
      }
      dir.close();
    }
    Serial.println("DONE");
    Serial.flush();
    Serial.setTxTimeoutMs(0);
    return true;
  }
  return false;
}
