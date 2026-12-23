#pragma once
#include "backup_image.h"

// Poczekalnia we flash i decyzja jednym zapisem NVS. Dwa obrazy: stan do wpisania i stan do wycofania;
// trzeci obszar trzyma surowe bajty Pokeboksu, gdy byl uszkodzony. Przed zapisem dziennika obowiazuje
// stary stan, po nim nowy, a start gry konczy zaczeta prace.
class BackupStore {
public:
  static constexpr uint32_t AREA_BYTES = 32 * 1024;
  static constexpr uint32_t STAGE_BYTES = 3 * AREA_BYTES;
  static_assert(PBX_FLASH_BYTES <= AREA_BYTES && backup_image::MAX_BYTES <= AREA_BYTES, "an area holds one image");

  enum Phase : uint8_t { IDLE, APPLY, ROLLBACK, UNREADABLE };  // UNREADABLE: praca w toku, ale nie wiadomo jaka
  enum Last : uint8_t { LAST_NONE, LAST_APPLIED, LAST_ROLLED_BACK };
  enum Which : uint8_t { TARGET, PREVIOUS };
  enum Stage : uint8_t {
    ST_OK,            // decyzja zapisana: trzeba od razu zrestartowac, bez zadnego zapisu gry
    ST_PENDING,       // poprzednia operacja niedokonczona
    ST_NO_FLASH,
    ST_BOX_LOCKED,    // Pokebox nowszy albo niedostepny: nic nie nadpisujemy
    ST_RAW_IN_USE,    // cofniecie potrzebuje surowych bajtow, ktore trzeba by nadpisac
    ST_NO_UNDO,
    ST_WRITE_FAILED,  // nic sie nie zmienilo
  };
  enum Boot : uint8_t { BOOT_NOTHING, BOOT_RESTART, BOOT_FAILED };

  // stage: obszar STAGE_BYTES; boxFlash: ten sam flash, ktorego uzywa box; marker: przestrzen znacznika Pokeboksu
  BackupStore(PokeboxFlash &stage, PokeboxFlash &boxFlash, Preferences &journal, Preferences &nvs, Preferences &marker,
              Pokebox &box)
      : stage(stage), boxFlash(boxFlash), journal(journal), nvs(nvs), marker(marker), box(box) {}

  void begin();
  Phase phase() const { return (Phase)j.phase; }
  Last last() const { return (Last)j.last; }

  // Wczytuje obraz do bufora MAX_BYTES i sprawdza go. 0 = nie ma albo jest uszkodzony.
  size_t load(Which which, uint8_t *buffer, backup_image::Info &info);

  Stage commit(const uint8_t *target, size_t targetBytes, const uint8_t *current, size_t currentBytes);
  Stage commitUndo(const uint8_t *current, size_t currentBytes);  // cel to obraz PREVIOUS

  // Przed wczytaniem gry. crashed: poprzedni start skonczyl sie awaria programu.
  Boot runPending(uint8_t *buffer, bool crashed);

  bool clear();  // WIPE: najpierw dziennik, potem obrazy

private:
  static constexpr uint8_t VERSION = 1;
  static constexpr uint8_t ATTEMPTS = 3;
#pragma pack(push, 1)
  struct Journal {
    uint8_t version;
    uint8_t phase;
    uint8_t target;  // indeks obrazu TARGET; PREVIOUS to drugi
    uint8_t last;
    uint32_t bytes[2];
    uint32_t crc[2];
    uint32_t rawCrc;
    uint32_t check;
  };
#pragma pack(pop)

  PokeboxFlash &stage, &boxFlash;
  Preferences &journal, &nvs, &marker;
  Pokebox &box;
  Journal j = {};

  bool save(Journal next);
  bool writeImage(uint8_t index, const uint8_t *data, size_t bytes);
  bool copyBox(bool toStage, uint32_t &crc);
  bool boxDamaged() const { return box.state() == PBX_CORRUPT || box.state() == PBX_FOREIGN; }
  Stage decide(Journal next);
  bool apply(Which which, uint8_t *buffer);
  bool applyRetrying(Which which, uint8_t *buffer);
};
