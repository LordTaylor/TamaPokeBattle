#pragma once
#include "backup_image.h"

// Pliki na karcie; prawdziwe w hardware/card_files_sd, udawane w testach.
class CardFiles {
public:
  virtual ~CardFiles() = default;
  virtual bool ready() = 0;
  virtual bool makeDir(const char *path) = 0;
  virtual size_t read(const char *path, uint8_t *out, size_t capacity) = 0;  // 0 = nie ma, blad albo za duzy
  virtual bool write(const char *path, const uint8_t *data, size_t n) = 0;
  virtual bool rename(const char *from, const char *to) = 0;
  virtual bool remove(const char *path) = 0;
};

// Automatyczne kopie na microSD: trzy ostatnie dni i jedna odlozona. Odlozona chroni bogatsza gre:
// po resecie albo na cudzej plytce nowa, pusta gra wypchnelaby w trzy dni wszystkie dobre kopie.
// Karta jest dodatkiem: kazdy blad tylko opoznia nastepna probe.
class BackupCard {
public:
  static constexpr uint8_t DAILY = 3, KEPT = 3, SLOTS = 4;
  static constexpr uint32_t DAY = 86400, RETRY = 3600;

  struct Copy {
    bool valid = false;
    uint32_t created = 0;
    uint16_t known = 0;  // gatunki w Pokedeksie: po tym widac, ze gra zaczela sie od nowa
    int16_t species = -1;
    uint8_t team = 0;
    uint16_t box = 0;
    char nick[PET_SLOT_NICK_BYTES] = "";
  };

  explicit BackupCard(CardFiles &files) : files(files) {}

  // buffer: MAX_BYTES na czas wywolania
  void scan(uint8_t *buffer);
  const Copy &copy(uint8_t slot) const { return copies[slot]; }
  int8_t newest() const;

  bool worthChecking(uint32_t now) const { return now && (int32_t)(now - nextTry) >= 0; }
  bool due(uint32_t now) const;  // po scan()
  void postpone(uint32_t now, uint32_t seconds) { nextTry = now + seconds; }

  // Zapisuje gotowy plik, sprawdza go odczytem do check i dopiero wtedy usuwa najstarsza kopie.
  bool save(const uint8_t *data, size_t n, uint32_t now, uint8_t *check);
  size_t load(uint8_t slot, uint8_t *buffer);  // 0 = nie ma albo uszkodzona

private:
  CardFiles &files;
  Copy copies[SLOTS];
  uint32_t nextTry = 1;

  uint8_t oldest(uint32_t now) const;
};
