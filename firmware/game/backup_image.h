#pragma once
#include <Preferences.h>
#include "backup_keys.h"
#include "pet_team.h"
#include "pokebox.h"

// Pelna kopia zapisu w jednym buforze (format TBK5): klucze NVS, druzyna i Pokebox.
// Czysta logika: bez USB, ekranu i zapisu do flash. Bufor daje wywolujacy (nigdy na stosie petli gry).
//
// Uklad: Header, sekcje (SectionHeader + dane), CRC32 calego obrazu. Liczby little-endian.
// Klucz z tabeli, ktorego nie ma w obrazie, nie istnial w zapisie: przywracanie musi go usunac.
namespace backup_image {

constexpr uint16_t FORMAT = 5;      // v1-v4 to stary PetBackup ("TBK1")
constexpr size_t MAX_BYTES = 32 * 1024 - 256;  // z zapasem na naglowek w poczekalni flash (32 KiB)
constexpr size_t FW_BYTES = 24;

enum SectionId : uint16_t { SEC_KEYS = 1, SEC_TEAM = 2, SEC_BOX = 3 };
enum : uint16_t { SEC_REQUIRED = 1 << 0 };  // czytnik, ktory nie zna tej sekcji, musi odrzucic plik

// Obrazy w poczekalni flash (backup_store); pliki maja 0
enum : uint8_t {
  KIND_SNAPSHOT = 1 << 0,  // zrzut stanu bez ocen: moze zawierac wartosci, ktorych parse() nie przepusci
  KIND_BOX_RAW = 1 << 1,   // Pokebox byl uszkodzony, jego bajty leza w osobnym obszarze poczekalni
};

#pragma pack(push, 1)
struct Header {
  char magic[4];  // "TBK5"
  uint16_t format;
  uint16_t minReader;  // najstarszy format czytnika, ktory zrozumie plik
  uint32_t total;      // caly obraz razem z koncowym CRC
  uint16_t headerBytes;  // sekcje zaczynaja sie za tyloma bajtami: nowe pola moga dojsc na koncu
  uint16_t dexCount;     // DEX_COUNT gry, ktora zrobila kopie
  uint32_t created;    // czas RTC, 0 = nieznany
  char fw[FW_BYTES];
  int16_t activeSpecies;  // -1 = jajko
  uint8_t teamCount;
  uint8_t sections;
  uint16_t boxCount;  // rekordy w sekcji Pokeboksu, razem z nieznanymi
  uint8_t damagedTeam;  // sloty druzyny, ktorych nie dalo sie odczytac przy robieniu kopii
  uint8_t kind;         // KIND_*, 0 = zwykly plik
};
struct SectionHeader {
  uint16_t id;
  uint16_t flags;
  uint32_t length;
  uint32_t crc;
};
#pragma pack(pop)
static_assert(sizeof(Header) == 52 && sizeof(SectionHeader) == 12, "TBK5 layout is stored in files");

enum Result : uint8_t {
  IMG_OK,
  IMG_NOT_BACKUP,  // to nie jest plik TBK5
  IMG_NEWER,       // plik z nowszej gry
  IMG_DAMAGED,     // uciety albo uszkodzony (dlugosc, CRC, budowa)
  IMG_BAD_VALUE,   // poprawny technicznie, ale wartosc popsulaby gre; Info::what mowi ktora
  IMG_MISSING,     // brak wymaganej czesci; Info::what mowi ktorej
  IMG_DUPLICATE,   // ten sam stworek w dwoch miejscach
  IMG_TOO_BIG,     // za maly bufor
};

struct Info {
  Header header = {};
  bool hasBox = false;      // false = kopia bez Pokeboksu (byl niedostepny)
  uint16_t boxUnknown = 0;  // rekordy, ktorych ta wersja gry nie zna; zostaja bajt w bajt
  uint16_t unknownKeys = 0; // klucze z innej wersji gry, pominiete
  char what[16] = "";       // nazwa klucza albo sekcji przy bledzie

  const uint8_t *keys = nullptr;
  size_t keysBytes = 0;
  const uint8_t *team = nullptr;  // TEAM_SIZE rekordow, pusty = same zera
  const uint8_t *box = nullptr;   // header.boxCount rekordow
};

// Wartosc po zastosowaniu zakresu z tabeli. data wskazuje w obraz (tekst i bloby), tekst nie ma NUL.
struct Value {
  int64_t num = 0;
  const uint8_t *data = nullptr;
  uint16_t length = 0;
};

struct BuildReport {
  size_t bytes = 0;
  uint8_t damagedTeam = 0;     // sloty druzyny, ktorych gra nie umiala wczytac
  uint16_t duplicates = 0;     // pominiete kopie tego samego stworka (druzyna i Pokebox)
  bool hasBox = false;         // false = kopia bez Pokeboksu, trzeba o tym powiedziec graczowi
  uint16_t boxUnknown = 0;
  char what[16] = "";
};

// Wywolujacy najpierw robi Pet::save(), bo klucze sa czytane z NVS. Wynik jest sprawdzany przez parse().
Result build(Preferences &nvs, const PetTeam &team, const Pokebox &box, const char *fw, uint32_t created,
             uint8_t *out, size_t capacity, BuildReport &report);

// Pelna walidacja. Niczego nie zapisuje; wskazniki w info zyja tak dlugo jak data.
Result parse(const uint8_t *data, size_t length, Info &info);

// Sama budowa i sumy. Dla obrazow z poczekalni: drobna usterka zapisu nie moze zablokowac wycofania.
Result parseStored(const uint8_t *data, size_t length, Info &info);

// Wartosc klucza z obrazu po udanym parse(); false = klucza nie bylo w zapisie.
bool find(const Info &info, const BackupKey &key, Value &value);
PetSlot slotAt(const uint8_t *records, uint16_t index);

uint32_t crc32(const void *data, size_t length, uint32_t previous = 0);

// Odroznia obrazy. Suma calego pliku sie do tego nie nadaje: plik konczy sie wlasnym CRC,
// wiec CRC32 kazdego poprawnego pliku razem z nim jest ta sama stala.
uint32_t imageId(const uint8_t *data, size_t length);

}  // namespace backup_image
