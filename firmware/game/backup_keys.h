#pragma once
#include <stddef.h>
#include <stdint.h>
#include "dex.h"
#include "pet.h"
#include "adventure.h"

// Jedno zrodlo prawdy o tym, co z NVS (przestrzen "tamapoke") trafia do pelnej kopii zapisu.
// Nowy klucz w grze = nowy wiersz w BACKUP_KEYS albo w BACKUP_SKIPPED; pilnuje tego backup_tests.
enum BackupKeyType : uint8_t { BK_BOOL = 1, BK_U8, BK_U16, BK_I16, BK_U32, BK_STR, BK_BLOB };

// Co zrobic z wartoscia spoza min..max
enum BackupKeyRule : uint8_t {
  BK_CLAMP,   // przyciac: gra dziala dalej
  BK_REJECT,  // odrzucic plik: wartosc popsulaby stan gry
  BK_NONE,    // zamienic na 0xFF ("brak")
};

struct BackupKey {
  const char *name;
  BackupKeyType type;
  int64_t min, max;  // liczby: zakres; BK_STR: najwieksza dlugosc bez NUL; BK_BLOB: dozwolona dlugosc
  BackupKeyRule rule;
  bool required;     // kopia bez tego klucza jest niekompletna
};

constexpr int64_t BK_U8_ANY = 0xFF, BK_U16_ANY = 0xFFFF, BK_U32_ANY = 0xFFFFFFFFLL;

// "ANY" = zakres poprawia juz Pet::load() albo wartosc nie ma granicy.
constexpr BackupKey BACKUP_KEYS[] = {
  { "init", BK_BOOL, 1, 1, BK_REJECT, true },
  // aktywny stworek
  { "dexn", BK_I16, -1, PET_COUNT, BK_REJECT, true },
  { "eggT2", BK_I16, 1, DEX_COUNT, BK_REJECT, true },
  { "uid", BK_U32, 0, BK_U32_ANY, BK_REJECT, true },
  { "favid", BK_U32, 0, BK_U32_ANY, BK_CLAMP, false },
  { "age", BK_U32, 0, 0x7FFFFFFF, BK_CLAMP, true },
  { "nick", BK_STR, 0, PET_SLOT_NICK_BYTES - 1, BK_REJECT, false },
  { "full", BK_U8, 0, 100, BK_CLAMP, false },
  { "joy", BK_U8, 0, 100, BK_CLAMP, false },
  { "ene", BK_U8, 0, 100, BK_CLAMP, false },
  { "hyg", BK_U8, 0, 100, BK_CLAMP, false },
  { "poop", BK_U8, 0, 3, BK_CLAMP, false },
  { "wgt", BK_U8, 0, 100, BK_CLAMP, false },
  { "gatk", BK_U8, 90, 110, BK_CLAMP, false },
  { "gdef", BK_U8, 90, 110, BK_CLAMP, false },
  { "gspe", BK_U8, 90, 110, BK_CLAMP, false },
  { "tatk", BK_U8, 0, 100, BK_CLAMP, false },
  { "tdef", BK_U8, 0, 100, BK_CLAMP, false },
  { "tspe", BK_U8, 0, 100, BK_CLAMP, false },
  { "bk", BK_BOOL, 0, 1, BK_CLAMP, false },
  { "shy", BK_BOOL, 0, 1, BK_CLAMP, false },
  { "eshy", BK_BOOL, 0, 1, BK_CLAMP, false },
  { "orig", BK_BOOL, 0, 1, BK_CLAMP, false },
  { "hat", BK_U8, 0, BK_U8_ANY, BK_CLAMP, false },
  { "stpk", BK_BOOL, 0, 1, BK_CLAMP, false },
  { "crack", BK_U8, 0, 3, BK_CLAMP, false },
  { "mist", BK_U8, 0, BK_U8_ANY, BK_CLAMP, false },
  { "sleep", BK_BOOL, 0, 1, BK_CLAMP, false },
  { "lend", BK_U8, 0, CER_RELEASE, BK_CLAMP, false },
  { "cerp", BK_U8, CER_NONE, CER_NONE, BK_REJECT, false },  // pozegnanie w toku: load() zamienilby stworka w jajko
  { "bond", BK_U8, 0, 100, BK_CLAMP, false },
  { "medal", BK_U16, 0, BK_U16_ANY, BK_CLAMP, false },
  { "pimin", BK_U32, 0, BK_U32_ANY, BK_CLAMP, false },
  { "edlv", BK_U8, 0, BK_U8_ANY, BK_CLAMP, false },
  { "edage", BK_U32, 0, BK_U32_ANY, BK_CLAMP, false },
  // Pokedex
  { "dexreg", BK_BLOB, 1, DEX_BITMAP_BYTES, BK_REJECT, true },
  { "dexsh", BK_BLOB, 1, DEX_BITMAP_BYTES, BK_REJECT, true },
  { "dexcgt", BK_BLOB, 1, DEX_BITMAP_BYTES, BK_REJECT, true },
  { "dexeb", BK_BLOB, EAST_DEX_BYTES, EAST_DEX_BYTES, BK_REJECT, false },  // East Blue, bez niego gra odtworzy wpisy z posiadanych
  { "dxrew", BK_U8, 0, BK_U8_ANY, BK_CLAMP, false },
  { "dxrw2", BK_U16, 0, BK_U16_ANY, BK_CLAMP, false },
  // postep i rekordy
  { "strk", BK_U16, 0, BK_U16_ANY, BK_CLAMP, false },
  { "bstrk", BK_U16, 0, BK_U16_ANY, BK_CLAMP, false },
  { "cday", BK_U32, 0, BK_U32_ANY, BK_CLAMP, false },
  { "tmedal", BK_U16, 0, BK_U16_ANY, BK_CLAMP, false },
  { "mstone", BK_U16, 0, BK_U16_ANY, BK_CLAMP, false },
  { "ghi", BK_U16, 0, BK_U16_ANY, BK_CLAMP, false },
  { "shi", BK_U16, 0, BK_U16_ANY, BK_CLAMP, false },
  { "chi", BK_U16, 0, BK_U16_ANY, BK_CLAMP, false },
  { "mhi", BK_U16, 0, BK_U16_ANY, BK_CLAMP, false },
  { "clhi", BK_U16, 0, BK_U16_ANY, BK_CLAMP, false },
  { "tyhi", BK_U16, 0, BK_U16_ANY, BK_CLAMP, false },
  { "bthi", BK_U16, 0, BK_U16_ANY, BK_CLAMP, false },
  { "bteh", BK_U16, 0, BK_U16_ANY, BK_CLAMP, false },
  { "rneh", BK_U16, 0, BK_U16_ANY, BK_CLAMP, false },
  { "bwin", BK_U16, 0, BK_U16_ANY, BK_CLAMP, false },
  { "bloss", BK_U16, 0, BK_U16_ANY, BK_CLAMP, false },
  { "bstk", BK_U16, 0, BK_U16_ANY, BK_CLAMP, false },
  { "bbstk", BK_U16, 0, BK_U16_ANY, BK_CLAMP, false },
  { "cfrm", BK_U8, 0, BK_U8_ANY, BK_CLAMP, false },
  { "hseal", BK_U8, 0, BK_U8_ANY, BK_CLAMP, false },
  // zadania dnia, plecak, wyprawa
  { "dgday", BK_U32, 0, BK_U32_ANY, BK_CLAMP, false },
  { "dgtype", BK_BLOB, DAILY_GOAL_COUNT, DAILY_GOAL_COUNT, BK_REJECT, false },
  { "dgprog", BK_BLOB, DAILY_GOAL_COUNT, DAILY_GOAL_COUNT, BK_REJECT, false },
  { "dgdone", BK_U8, 0, BK_U8_ANY, BK_CLAMP, false },
  { "items", BK_BLOB, EXP_ITEM_COUNT, EXP_ITEM_COUNT, BK_REJECT, false },
  { "exend", BK_U32, 0, BK_U32_ANY, BK_CLAMP, false },
  { "exrwd", BK_U8, 0, BK_U8_ANY, BK_CLAMP, false },
  { "exsite", BK_U8, 0, EXPEDITION_SITE_COUNT - 1, BK_NONE, false },
  { "exmins", BK_U8, 0, BK_U8_ANY, BK_CLAMP, false },
  { "exsteps", BK_U16, 0, BK_U16_ANY, BK_CLAMP, false },
  { "exbonus", BK_U8, 0, BK_U8_ANY, BK_CLAMP, false },
  // kroki i dzienne limity
  { "stday", BK_U32, 0, BK_U32_ANY, BK_CLAMP, false },
  { "stoday", BK_U32, 0, BK_U32_ANY, BK_CLAMP, false },
  { "stotal", BK_U32, 0, BK_U32_ANY, BK_CLAMP, false },
  { "stdone", BK_U8, 0, BK_U8_ANY, BK_CLAMP, false },
  { "stmil", BK_U8, 0, BK_U8_ANY, BK_CLAMP, false },
  { "stpend", BK_U8, 0, BK_U8_ANY, BK_CLAMP, false },
  { "lmday", BK_U32, 0, BK_U32_ANY, BK_CLAMP, false },
  { "shkday", BK_U32, 0, BK_U32_ANY, BK_CLAMP, false },
  { "shkcnt", BK_U8, 0, BK_U8_ANY, BK_CLAMP, false },
  { "wday", BK_U32, 0, BK_U32_ANY, BK_CLAMP, false },
  { "whour", BK_U32, 0, BK_U32_ANY, BK_CLAMP, false },
  { "wjoy", BK_U8, 0, BK_U8_ANY, BK_CLAMP, false },
  { "wjhr", BK_U8, 0, BK_U8_ANY, BK_CLAMP, false },
  { "wbond", BK_U8, 0, BK_U8_ANY, BK_CLAMP, false },
  // trener i PvP (nicki rywali i ID ich plytek w odznakach: zgoda w planie kopii)
  { "trainer", BK_STR, 0, TRAINER_NAME_MAX, BK_REJECT, false },
  { "tlvl", BK_U8, 0, BK_U8_ANY, BK_CLAMP, false },
  { "tprog", BK_U16, 0, BK_U16_ANY, BK_CLAMP, false },
  { "twin", BK_U16, 0, BK_U16_ANY, BK_CLAMP, false },
  { "tlos", BK_U16, 0, BK_U16_ANY, BK_CLAMP, false },
  { "tdrw", BK_U16, 0, BK_U16_ANY, BK_CLAMP, false },
  { "tseq", BK_U32, 0, BK_U32_ANY, BK_CLAMP, false },
  { "thist", BK_BLOB, PVP_HISTORY_SIZE * sizeof(PvpHistoryEntry), PVP_HISTORY_SIZE * sizeof(PvpHistoryEntry), BK_REJECT, false },
  { PVP_BADGE_KEY, BK_BLOB, PVP_BADGE_BLOB_BYTES, PVP_BADGE_BLOB_BYTES, BK_REJECT, false },
  // podroze, inkubator, liga i album (adventure.cpp sprawdza wartosci przy wczytaniu)
  { "trvl", BK_U8, 0, AREA_COUNT, BK_CLAMP, false },
  { "incub", BK_BLOB, sizeof(IncubatorEgg), sizeof(IncubatorEgg), BK_REJECT, false },
  { "bag2", BK_BLOB, BAG_COUNT, BAG_COUNT, BK_REJECT, false },
  { "owed", BK_BLOB, BAG_COUNT, BAG_COUNT, BK_REJECT, false },
  { "chain", BK_BLOB, sizeof(Chain), sizeof(Chain), BK_REJECT, false },
  { "album", BK_BLOB, sizeof(AlbumEvent) * ALBUM_SIZE, sizeof(AlbumEvent) * ALBUM_SIZE, BK_REJECT, false },
  { "world", BK_BLOB, sizeof(WorldStats), sizeof(WorldStats), BK_REJECT, false },
  { "gifday", BK_U32, 0, BK_U32_ANY, BK_CLAMP, false },
  // ustawienia
  { "lang", BK_U8, 0, BK_U8_ANY, BK_CLAMP, false },
  { "snd", BK_BOOL, 0, 1, BK_CLAMP, false },
  { "sndm", BK_U8, 0, 3, BK_CLAMP, false },  // SOUND_FULL
  { "psave", BK_BOOL, 0, 1, BK_CLAMP, false },
};
constexpr size_t BACKUP_KEY_COUNT = sizeof(BACKUP_KEYS) / sizeof(BACKUP_KEYS[0]);
constexpr size_t BACKUP_BLOB_MAX = 400;  // najwiekszy blob: album
static_assert(sizeof(AlbumEvent) * ALBUM_SIZE <= BACKUP_BLOB_MAX, "blob buffers");

// Pliki przechowuja te bloby w calosci. Zmiana rozmiaru = kod czytajacy stara dlugosc, inaczej gra odrzuci stare kopie.
static_assert(DAILY_GOAL_COUNT == 3 && EXP_ITEM_COUNT == 4 && PVP_HISTORY_SIZE * sizeof(PvpHistoryEntry) == 100 &&
              PVP_BADGE_BLOB_BYTES == 240 && BAG_COUNT == 4 && ALBUM_SIZE == 50, "blob sizes are stored in TBK5 files");

// Celowo poza kopia.
constexpr const char *BACKUP_SKIPPED[] = {
  "seen",      // przywracanie go usuwa: bez glodu za czas od zrobienia kopii
  "fixedPet",  // wyjatek tej jednej plytki
  "tfarm",     // ochrona przed farmieniem na tej plytce; import jej nie cofa
  "rwdid",     // numer ostatniej wspolnej nagrody na tej plytce
  PVP_BATTLE_KEY, "teamsw", "trade",                 // operacje w toku
  "team0", "team1", "team2", "team3", "team4",       // osobna sekcja druzyny
  "spec", "eggT",                                    // stare klucze, zastapione przez dexn i eggT2
};
