#pragma once
#include "backup_restore.h"
#include "backup_store.h"

// Protokol kopii zapisu przez USB: jedna linia polecenia, odpowiedzi zaczynaja sie od "BK ".
// Dane ida kawalkami do 1 KiB w base64 z CRC, wiec zgubiony kawalek mozna powtorzyc.
// <crc> calego pliku to imageId(): CRC32 bez czterech ostatnich bajtow.
//
//   BKINFO <n>                  stan plytki; n wraca w odpowiedzi
//   BKGET [PREV|NEXT]           kopia do bufora (albo obraz z poczekalni)
//   BKREAD <od> <ile>           kawalek bufora
//   BKPUT <bajty> <crc>         poczatek wysylania pliku
//   BKWRITE <od> <crc> <base64>
//   BKCHECK                     walidacja i porownanie, bez zapisu
//   BKCOMMIT <crc>              przywrocenie pliku o tej sumie i restart
//   BKUNDO [<crc>]              podsumowanie cofniecia; z suma: cofniecie i restart
//   BKRETRY                     tylko na ekranie bledu: jeszcze jedna proba
//   BKEND                       zwolnienie bufora
class BackupUsb {
public:
  static constexpr size_t CHUNK_BYTES = 1024;
  static constexpr uint32_t IDLE_MS = 120000;       // tyle ciszy zwalnia bufor (BKINFO podtrzymuje)
  static constexpr uint32_t MIN_FREE_ENTRIES = 100;  // zapas NVS na wpisanie calej kopii

  struct Platform {
    const char *firmware;
    void (*send)(const char *line);
    uint32_t (*now)();              // czas RTC
    const char *(*busy)();          // nullptr = mozna robic kopie; inaczej powod
    uint32_t (*freeEntries)();      // wolne wpisy NVS
    uint8_t *(*allocate)(size_t);   // PSRAM; nullptr = brak pamieci
    void (*release)(uint8_t *);
    void (*restoring)();            // ekran "przywracam", przed pierwszym zapisem do flash
  };
  enum Result : uint8_t { NOT_MINE, HANDLED, RESTART };

  BackupUsb(const Platform &os, Preferences &nvs, Pet &pet, PetTeam &team, Pokebox &box, BackupStore &store)
      : os(os), nvs(nvs), pet(pet), team(team), box(box), store(store) {}

  // Po nieudanym wycofaniu gra nie jest wczytana: dziala tylko odczyt obrazow i BKRETRY.
  void setFailed() { failed = true; }
  Result handle(const char *line, uint32_t ms);

  // To samo bez USB, dla kopii na karcie. Bufory maja MAX_BYTES.
  size_t buildFile(uint8_t *out);                             // 0 = gra zajeta albo blad
  const char *restoreFile(const uint8_t *data, size_t n);     // nullptr = decyzja zapisana, trzeba zrestartowac
  void tick(uint32_t ms);

private:
  const Platform os;
  Preferences &nvs;
  Pet &pet;
  PetTeam &team;
  Pokebox &box;
  BackupStore &store;
  bool failed = false;
  uint8_t *buffer = nullptr;
  size_t bytes = 0;     // rozmiar pliku w buforze
  size_t received = 0;  // ile juz przyszlo od poczatku
  uint32_t wantCrc = 0;
  uint32_t lastUse = 0;

  bool open();
  void close();
  Result error(const char *why, const char *what = "");
  const char *blocked() const;
  Result info(const char *args);
  Result get(const char *args);
  Result read(const char *args);
  Result put(const char *args);
  Result write(const char *args);
  Result restore(const char *args, bool commit);
  Result undo(const char *args);
  const char *makeTarget(const uint8_t *data, size_t n, backup_image::Info &file, uint8_t *out, backup_image::PrepareReport &report);
  const char *commitTarget(const uint8_t *target, size_t n);
  Result finish(const char *why);  // nullptr = decyzja zapisana
};

namespace backup_usb {
size_t encode64(const uint8_t *data, size_t n, char *out);                    // out: 4 * ((n + 2) / 3) + 1
bool decode64(const char *text, uint8_t *out, size_t capacity, size_t &n);
}
