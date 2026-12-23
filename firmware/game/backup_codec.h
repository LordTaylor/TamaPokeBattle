#pragma once
#include "backup_image.h"

// Wspolne klocki formatu TBK5: zapis do bufora, rekordy kluczy i ich odpowiedniki w NVS.
// Uzywaja ich backup_image (plik) i backup_restore (zrzut stanu, przygotowanie i wpisanie).
namespace backup_image {

extern const char MAGIC[4];
constexpr size_t CRC_BYTES = 4;

// Zapis do bufora z kontrola miejsca; po przepelnieniu kolejne zapisy nic nie robia.
struct Writer {
  uint8_t *out;
  size_t capacity;
  size_t at = 0;
  bool overflow = false;

  void put(const void *data, size_t n);
  size_t openSection();
  void closeSection(size_t start, uint16_t id);
};

// Bufor z miejscem na naglowek; finishImage() wpisuje go i dopisuje CRC. 0 = nie zmiescilo sie.
Writer startImage(uint8_t *out, size_t capacity);
size_t finishImage(Writer &w, Header &h, const char *fw, uint32_t created);

struct KeyRecord {
  const char *name;
  uint8_t nameLength, type;
  uint16_t length;
  const uint8_t *data;
};
// Jeden rekord sekcji kluczy; at przesuwa sie za niego. false = uciety albo bledny.
bool nextKey(const uint8_t *keys, size_t bytes, size_t &at, KeyRecord &r);
bool sameName(const KeyRecord &r, const char *name);
bool findRecord(const Info &info, const char *name, KeyRecord &r);  // bez sprawdzania zakresu

uint8_t numberBytes(uint8_t type);  // 0 = tekst albo blob
int64_t readNumber(uint8_t type, const uint8_t *data);
int64_t loadNumber(Preferences &nvs, const BackupKey &k, uint8_t fallback);
void putKey(Writer &w, const BackupKey &k, const void *data, uint16_t length);
void putNumber(Writer &w, const BackupKey &k, int64_t value);
bool exportKey(Writer &w, Preferences &nvs, const BackupKey &k);  // false = nie da sie go wiernie odczytac
void setWhat(char (&what)[16], const char *text);

}  // namespace backup_image
