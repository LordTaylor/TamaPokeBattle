// TamaPoke - tamagotchi pixel art inspirado en la gen 1
// para Waveshare ESP32-S3-Touch-AMOLED-1.75
//
// Librerias (Library Manager o repo de Waveshare):
//   - "GFX Library for Arduino" (moononournation), con soporte CO5300 QSPI
//   - "SensorLib" (Lewis He), driver tactil CST9217
//
// Placa: ESP32S3 Dev Module | Flash 16MB | PSRAM: OPI PSRAM | USB CDC On Boot: Enabled
//
// Los sprites y la tabla de especies se generan con tools/sprites.py (emit).

#include <Arduino.h>
#include <Wire.h>
#include <Preferences.h>
#include <esp_sleep.h>
#include "Arduino_GFX_Library.h"
#include "TouchDrvCSTXXX.hpp"
#include "pin_config.h"
#include "species.h"
#include "dex.h"
#include "regions.h"
#include "dex_index.h"
#include "pet.h"
#include "accessory.h"
#include "pet_team.h"
#include "pokebox.h"
#include "pokebox_flash_esp.h"
#include "pokebox_transfer.h"
#include "pokebox_view.h"
#include "backup_usb.h"
#include "backup_card.h"
#include "card_copies.h"
#include "card_files_sd.h"
#include <esp_heap_caps.h>
#include <esp_system.h>
#include <nvs.h>
#include "hold_confirm.h"
#include "sdmon.h"
#include "asset_pack.h"
#include "rtcbat.h"
#include "pvp_ui.h"
#include "power_status.h"
#include "display_idle.h"
#include "i18n.h"
#include "audio.h"
#include "battle.h"
#include "battle_anim.h"
#include "pet_motion.h"
#include "pocket_ui.h"
#include "ball_picker.h"
#include "pocket_pages.h"
#include "wardrobe.h"
#include "catch_screen.h"
#include "battle_moves.h"
#include "time_utils.h"
#include "dayphase.h"
#include "imu.h"
#include "training_ui.h"
#include "chess_ui.h"
#include "chess_worker.h"
#include "chess_table.h"
#include "snack_menu.h"
bool berryPage=false;
training::Round arcade;
int8_t pendingGame=-1;
training::Difficulty gameLevel=training::Normal;
chess::Level chessLevel=chess::Normal;
#ifdef TAMAPOKE_LOCAL_TEST
#include "pvp_diag.h"
#endif

// Version del firmware. Subir este numero en cada release (y manifest.json para
// el instalador web). Se muestra en la pantalla de ajustes y por serie al arrancar.
#if defined(TAMAPOKE_LOCAL_TEST) && defined(TAMAPOKE_GEN3_RELEASE)
#error "TAMAPOKE_LOCAL_TEST and TAMAPOKE_GEN3_RELEASE are mutually exclusive"
#endif
#if DEX_COUNT > 251 && !defined(TAMAPOKE_LOCAL_TEST) && !defined(TAMAPOKE_GEN3_RELEASE)
#error "Gen-3 source requires an explicit local-test or release build profile"
#endif
#ifdef TAMAPOKE_LOCAL_TEST
#define FW_VERSION "1.36.2-hoenn-walk-local"
#elif defined(TAMAPOKE_GEN3_RELEASE)
#define FW_VERSION "1.48.0-east-blue"
#else
#define FW_VERSION "1.35.3-soft-step"
#endif
#define HELP_PAGE_COUNT 8
#define HELP_LINE_COUNT 6

Arduino_DataBus *bus = new Arduino_ESP32QSPI(
  LCD_CS, LCD_SCLK, LCD_SDIO0, LCD_SDIO1, LCD_SDIO2, LCD_SDIO3);
Arduino_CO5300 *panel = new Arduino_CO5300(
  bus, LCD_RESET, 0 /*rotation*/, LCD_WIDTH, LCD_HEIGHT, 6, 0, 0, 0);
// Framebuffer completo en PSRAM: dibujamos todo y hacemos flush() (sin parpadeo)
pages::Typography pen;
bool deviceDetails=false, bagOpen=false;
Arduino_Canvas *gfx = new Arduino_Canvas(LCD_WIDTH, LCD_HEIGHT, panel);

TouchDrvCST92xx touch;
#include "trade.h"
#include "pvp_espnow_link.h"
Pet pet;
PetTeam petTeam(pet);
EspPartitionFlash pokeboxFlash(0, PBX_FLASH_BYTES);
EspPartitionFlash backupFlash(BackupStore::AREA_BYTES, BackupStore::STAGE_BYTES);  // za Pokeboksem
Preferences pokeboxMarker;
Pokebox pokebox(pokeboxFlash,pokeboxMarker);
Preferences backupNvs, backupJournal;  // ta sama przestrzen co Pet; dziennik osobno, zeby reset gry go nie mylil
BackupStore backupStore(backupFlash,pokeboxFlash,backupJournal,backupNvs,pokeboxMarker,pokebox);
PvpEspNowLink exchangeRadio;
Trade exchangeGame(petTeam,exchangeRadio,&pokebox);
ChessLink chessLink(exchangeRadio);
constexpr pocket::Rect chooseMember{72,341,106,46}, tradeMember{181,341,104,46}, freeMember{288,341,106,46};
constexpr pocket::Rect resumeTrade{119,341,228,46};  // 5 pokeboli obok aktywnego stworka (NVS)

// sprite animado de la SD para la especie actual (si existe el archivo)
SdMon mon;          // sprite B/N (respaldo y minijuego si no hay PMD)
PmdMon pmd;         // sprite PMD multi-accion (pantalla principal)
PmdMon evoPmd;      // forma anterior, solo durante el parpadeo de evolucion
PmdMon wildPmd;     // rival salvaje en la pantalla de combate
battle_anim::Round battleAnim;  // blows of the last round, in every kind of battle
int16_t monFor = -2;
bool monShinyFor = false;

// comportamiento del bicho en pantalla
struct {
  uint8_t mode = 0;     // 0 idle, 1 paseo, 2 gesto one-shot
  uint8_t act = PMD_IDLE;
  uint32_t t0 = 0;      // inicio de la animacion en curso
  uint32_t until = 0;   // fin del estado actual
  float x = 233, targetX = 233;
} beh;
#define PET_GROUND 304  // linea de suelo de la mascota
PmdMon galleryPmd;  // sprite grande de la vista detalle de la galeria (PMD/TPK2, legal)

// galeria pokedex
bool galleryOpen = false;
bool galleryFromBox = false;
bool galleryDirty = false;
int galleryPage = 0;        // 10 paginas de 16
int16_t galleryDetail = 0;  // dex en vista detalle, 0 = rejilla
uint8_t galleryFilter = DEXF_ALL;  // DexFilter
DexIndex galleryIndex;             // widoczne gatunki, przebudowa w renderGallery()
uint8_t galleryRegion = 0;  // 0 = all, otherwise one-based region
constexpr int GALLERY_REGION_COUNT=REGION_COUNT+1;

bool screenOff = false;       // pulsacion corta del boton PWR
bool cardOpen = false;        // ficha del bicho (deslizar vertical)
bool kbOpen = false;          // teclado para renombrar al bicho
char nameBuf[12] = "";
uint8_t nameLen = 0;
uint8_t kbTarget = 0;  // 0 = imie stworka, 1 = nick trenera (PvP)
#define CARD_COUNT 13
wardrobe::Picker hats;
uint8_t cardPage = 0;         // 0 perfil ... 7 expedicion, 8 pasos/trail, 9 walka PvP, 10 druzyna, 11 Pokebox, 12 przygoda
uint8_t boxPage = 0;
uint8_t boxSort = 0;          // 0 dex, 1 tipo, 2 criados primero
bool expeditionTrainChoiceOpen = false;
ExpeditionSite expeditionSiteChoice = EXP_SITE_COAST;
bool clockOpen = false;       // pantalla de ajuste de hora (deslizar abajo)
int clockH = 12, clockM = 0;  // hora en edicion
bool powerSave = false;       // ahorro opcional: off por defecto
bool helpOpen = false;
uint8_t helpPage = 0;
bool uiDirty = true;
bool cardDirty = true;
bool clockDirty = true;
bool helpDirty = true;
bool keyboardDirty = true;
bool gameMenuDirty = true;
bool battleDirty = true;
bool starterDirty = true;

int8_t watermarkDrawnSlot = -1;

// escena de bano: espuma sobre el bicho y limpieza al reventar
uint32_t bathUntil = 0;
bool bathPending = false;
struct { int16_t x, y; uint8_t r, ph; } bubbles[14];
uint32_t feedMenuUntil = 0;   // selector de comida abierto hasta este millis
uint32_t nextAmbientSoundAt = 0;

// minijuego "toques": mantener la pokeball en el aire
bool gameOpen = false;
bool gameMenuOpen = false;
uint8_t gameMode = 0;  // 0 ball, 1 catch, 2 memo
constexpr uint8_t CHESS_MODE = 9;  // 5-8 are the arcade games
constexpr int8_t CHESS_CHOICE = 6, BOAT_CHOICE = 7;  // second page of the game menu
uint8_t gameMenuPage = 0;
chessui::Game *chessGame = nullptr;  // only while the chess screen is open
ChessWorker chessWorker;
uint8_t chessDefence = 0, chessJoy = 0;
bool chessRadio = false;     // the open game is against a second board
bool chessAtTable = false;   // no board yet, or the game was called off
bool chessOpen() { return gameOpen && gameMode == CHESS_MODE && chessGame; }
uint32_t gameOverUntil = 0;
float ballX, ballY, ballVX, ballVY, gamePetX;
uint8_t gameScore, gameMisses;
float hitX, hitY;             // ultimo golpe (anillo de impacto)
uint32_t hitTime = 0;
uint32_t ballLastHitAt = 0;
bool gameNewHi = false;
uint8_t gameGain = 0;
uint32_t catchUntil = 0, catchTargetUntil = 0;
int16_t catchX = 0, catchY = 0;
uint8_t catchIcon = 0;
uint8_t memoSeq[14] = { 0 };
uint8_t memoLen = 0, memoShow = 0, memoInput = 0, memoRounds = 0;
uint32_t memoNextAt = 0;
bool memoShowing = false;
int8_t memoActivePad = -1, memoFlashPad = -1, memoHintPad = -1;
bool memoFlashGood = false;
uint32_t memoFlashUntil = 0, memoFailUntil = 0, memoTurnUntil = 0;
int16_t cleanX[4] = { 0 }, cleanY[4] = { 0 };
bool cleanAlive[4] = { false };
uint32_t cleanUntil = 0, cleanSpawnAt = 0;
uint8_t cleanActive = 0;
uint8_t typeEnemy = TYPE_GRASS;
uint8_t typeChoice[3] = { TYPE_FIRE, TYPE_WATER, TYPE_GRASS };
uint8_t typeCorrect = 0;
uint32_t typeUntil = 0;

// saco de entrenamiento (entrena la fuerza)
bool sackOpen = false;
uint32_t sackUntil = 0, sackOverUntil = 0;
uint16_t sackHits = 0;
float sackShake = 0;
uint8_t sackGain = 0;
bool sackNewHi = false;

bool battleOpen = false;
bool battleResolved = false;
int16_t battleDex = 0;
uint8_t battleLevel = 1;
BattleStats battlePlayer = {};
BattleStats battleEnemy = {};
BattleResult battleResult = {};
BattleRuntime battleRun = {};
BattleTurnResult battleTurn = {};
BattleAction battleLastAction = BATTLE_ATTACK;
BattleReward battleReward = {};
char battleMsg[48] = "";
bool battleCatchOffered = false;
bool battleCatchTried = false;
bool battleCatchDone = false;
bool battleCatchSuccess = false;
bool battlePlainMoves = false;
bool battleKeepPending = false;  // zlapany i juz zapisany: gracz potwierdza albo zostawia sam wpis
bool battleKept = false;         // trafil do druzyny
bool battleBoxed = false;        // druzyna pelna: trafil do Pokeboksu
bool battleStoreFailed = false;  // zapis nie wyszedl: ekran wyboru zostaje, mozna ponowic
PetSlot battleFresh = {};        // zlapany osobnik: ten sam uid i geny przy kazdej probie zapisu
bool battleRespectCatch = false;
CatchRing catchRing;
bool battleLowHpWarned = false;

#define WILD_COOLDOWN_MS (20UL * 60UL * 1000UL)
#define WILD_PROMPT_MS 20000UL
#define WILD_CHECK_MS 60000UL
uint32_t wildPromptUntil = 0;
uint32_t nextWildEligible = 0;
uint32_t lastWildCheck = 0;
// Spotkanie co losowe STEP_ENCOUNTER_MIN..MAX krokow: licznik tylko w RAM (bez zmian w save), restart zaczyna odliczanie od nowa.
uint16_t stepsToEncounter = 0;
bool stepEncounterPending = false;
#define STEP_ENCOUNTER_MIN_GAP_MS (3UL * 60UL * 1000UL)
uint32_t lastWildEventAt = 0;
int16_t wildPromptDex = 0;
uint8_t wildPromptLevel = 1;
bool wildPromptShiny = false;
bool battleShiny = false;

#define PET_EVENT_COOLDOWN_MS (15UL * 60UL * 1000UL)
#define PET_EVENT_PROMPT_MS 18000UL
#define PET_EVENT_CHECK_MS 60000UL
uint32_t petEventUntil = 0;
uint32_t nextPetEventEligible = 0;
uint32_t lastPetEventCheck = 0;
uint8_t petEventType = PET_EVENT_BERRY;
uint32_t petEventFeedbackUntil = 0;
char petEventMsg[48] = "";
uint32_t morningUntil = 0;
uint32_t eggWiggleUntil = 0;

int sceneHour();
uint8_t currentDayPhase();
bool mainScreenReadyForShake();
void maybeOfferMorning(uint32_t now);
uint32_t pmdActTotalMs(const PmdAct &a);
bool watermarkNeedsRedraw();
bool overlayNeedsRedraw();
void flushStampedFrame();
void startBattleWith(int16_t forcedDex, uint8_t forcedLevel, int8_t forcedShiny = -1);
void startWildBattle(int16_t dex, uint8_t level, int8_t shiny);
void startBattle();
int16_t rollWild();
bool rollShiny();
void lockTouchBrief(uint16_t ms = 160);
void handleTouch();
void closeChess();
void renderChess();
void finishArcade();
void chessTouch(bool pressed, int16_t x, int16_t y, uint32_t now);
void turnGameMenu(uint8_t page);
void typeText(char *buf, size_t len, const DexEntry &d);
const char *battleTypeName(uint8_t type);
void drawPocketMon(PmdMon &m, int dex, int x, int y, int w, int h, uint8_t hat);
void drawBattleMon(PmdMon &m, int dex, battle_anim::Side side, int x, int ground, int w, int h, uint8_t hat, int ceiling);
void drawBattlePair(int foeDex);
#define CX 233  // centro de la pantalla redonda
uint32_t lastInteract = 0;
#include "adventure_app.h"
#include "east_blue_start.h"
bool starterEast = false;

// las 9 especies con sprite propio en flash (respaldo sin SD): dex -> indice
int flashIdxForDex(int16_t dex) {
  static const int8_t IDX[10] = { -1, 3, 4, 5, 0, 1, 2, 6, 7, 8 };
  return (dex >= 1 && dex <= 9) ? IDX[dex] : -1;
}

#define CY 233
#define PET_CY 202  // centro vertical del sprite

static const uint16_t INK_K = 0x18C4;  // spriteColor('k')

void loadPowerSave() {
  Preferences p;
  p.begin("tamapoke", true);
  powerSave = p.getBool("psave", false);
  p.end();
}

void setPowerSave(bool on) {
  powerSave = on;
  Preferences p;
  p.begin("tamapoke", false);
  p.putBool("psave", powerSave);
  p.end();
}

// grietas del huevo (pixeles 'k' sobre el sprite)
static const uint8_t CRACK1[][2] = { {15,8},{16,9},{15,10} };
static const uint8_t CRACK2[][2] = { {11,13},{12,14},{11,15},{20,12},{19,13},{20,14} };
// estrellas del modo noche
static const uint16_t STARS[][2] = { {120,140},{330,120},{370,210},{95,230},{280,90},{160,95} };

bool wasPressed = false;
// eleccion de inicial (primera partida): primero region, despues 3 starters.
uint8_t starterPage=0;
uint8_t starterRegion = 0xFF;  // se elige en cada arranque si el starter sigue pendiente
uint8_t starterPreview = 0xff;
// boton-CTA de evolucion (centrado, mitad de pantalla)
#define EVO_BTN_W 256
#define EVO_BTN_H 64
#define EVO_BTN_X (CX - EVO_BTN_W / 2)
#define EVO_BTN_Y 172
// boton-CTA de despedida (mas ancho: lleva el nombre + frase)
#define FAR_BTN_W 408
#define FAR_BTN_H 58
#define FAR_BTN_X (CX - FAR_BTN_W / 2)
#define FAR_BTN_Y 176
// el CST9217 avisa por el pin INT cuando hay datos tactiles; lo usamos para no
// leer el bus I2C mientras el chip esta dormido (esa lectura se colgaba ~1s)
volatile bool gTouchIrq = false;
void IRAM_ATTR touchIsr() { gTouchIrq = true; }
uint32_t lastRender = 0;
uint32_t lastLoopStart = 0;
uint32_t perfRenderLastMs = 0, perfRenderMaxMs = 0;
uint32_t perfLoopLastMs = 0, perfLoopMaxMs = 0;
uint32_t perfRenderCount = 0, perfRenderSkipCount = 0;
// proteccion del AMOLED: atenuado por inactividad
uint8_t dimStage = 0;        // 0 despierto, 1 atenuado (90s), 2 casi apagado (5min)
bool swallowGesture = false; // el toque que despierta no acciona nada
uint32_t ignoreTouchUntil = 0;
uint32_t holdStart = 0;     // pulsacion larga sobre el bicho
uint32_t confirmUntil = 0;  // dialogo "soltar?" activo hasta este millis
constexpr uint32_t RELEASE_DIALOG_MS = 10000;
constexpr pocket::Rect releaseYes{118,252,100,52}, releaseNo{248,252,100,52};
HoldConfirm releaseHold;    // wypuszczenie wymaga przytrzymania przycisku
uint8_t choiceKind = 0;     // 0 ninguno, 1 evolucion, 2 despedida, 3 objetivo de evolucion
uint32_t choiceUntil = 0;   // se cierra solo a este millis
int16_t tX0, tY0, tXl, tYl; // gesto en curso (inicio y ultima posicion)
uint32_t tStart = 0;
bool holdFired = false;

void markUiDirty() {
  uiDirty = true;
  starterDirty = true;
  cardDirty = true;
  clockDirty = true;
  helpDirty = true;
  keyboardDirty = true;
  gameMenuDirty = true;
  battleDirty = true;
  galleryDirty = true;
}

void lockTouchBrief(uint16_t ms) {
  uint32_t until = millis() + ms;
  if (until > ignoreTouchUntil) ignoreTouchUntil = until;
  wasPressed = false;
  swallowGesture = true;
}

const char *screenName() {
  if (kbOpen) return "keyboard";
  if (pet.awaitingStarter()) return starterEast ? "east-blue" : "starter";
  if (galleryOpen) return galleryDetail ? "gallery-detail" : "gallery-grid";
  if (chessOpen()) return "chess";
  if (gameOpen) return "game";
  if (sackOpen) return "sack";
  if (battleOpen && catchRing.active) return "catch-ring";
  if (battleOpen && battleKeepPending) return "catch-choice";
  if (battleOpen) return battleResolved ? "battle-result" : "battle";
  if (helpOpen) return "help";
  if (clockOpen) return "settings";
  if (cardOpen) return hats.active ? "hats" : "card";
  if (gameMenuOpen) return "game-menu";
  return screenOff ? "screen-off" : "main";
}

bool staticScreenClean() {
  if (overlayNeedsRedraw()) return false;
  if (kbOpen) return !keyboardDirty;
  if (pet.awaitingStarter()) return !starterEast && !starterDirty;
  if (galleryOpen && !galleryDetail) return !galleryDirty;
  if (chessOpen()) return !chessGame->dirty;
  if (battleOpen && battleResolved) return !catchRing.active && !battleDirty;
  if (helpOpen) return !helpDirty;
  if (clockOpen) return !clockDirty;
  if (cardOpen) return !cardDirty;
  if (gameMenuOpen) return !gameMenuDirty;
  return false;
}

// ---------- kopia zapisu (backup_usb, backup_store) ----------

static void showRestoreScreen(StrId title, StrId hint) {
  screenOff = false;
  panel->setBrightness(180);
  pocket::View v{gfx->getFramebuffer()};
  v.scene(false, false);
  v.label(CX, 335, 370, 26, T(title), pocket::gold);
  v.label(CX, 378, 330, 19, T(hint), pocket::ice);
  gfx->flush();
}

static uint32_t freeNvsEntries() {
  nvs_stats_t s;
  return nvs_get_stats(nullptr, &s) == ESP_OK ? s.available_entries : 0;
}

static const char *backupBusy() {
  if (pvpAppActive() || pvpAppRadioOn()) return "pvp";
  if (exchangeGame.active() || exchangeGame.pending() || party.active()) return "trade";
  if (chessLink.active()) return "chess";
  if (battleOpen || catchRing.active) return "battle";
  if (pet.ceremony != CER_NONE) return "farewell";
  if (pet.evolving()) return "evolution";
  return nullptr;
}

static const BackupUsb::Platform BACKUP_PLATFORM = {
  FW_VERSION,
  [](const char *line) { Serial.println(line); },
  rtcEpoch,
  backupBusy,
  freeNvsEntries,
  [](size_t n) { return (uint8_t *)heap_caps_malloc(n, MALLOC_CAP_SPIRAM); },
  [](uint8_t *p) { heap_caps_free(p); },
  [] { showRestoreScreen(S_RESTORING, S_KEEP_POWER); },
};
BackupUsb backupUsb(BACKUP_PLATFORM, backupNvs, pet, petTeam, pokebox, backupStore);

// true = polecenie kopii. Domyslny limit wysylania 0 ucialby dlugie linie, gdy komputer nie nadaza.
static bool backupSerialCommand(const String &line) {
  if (!line.startsWith("BK")) return false;
  adventure.flush();  // kopia ma zawierac takze ostatnie kroki jajka
  Serial.setTxTimeoutMs(1500);
  const auto result = backupUsb.handle(line.c_str(), millis());
  Serial.flush();
  Serial.setTxTimeoutMs(0);
  if (result == BackupUsb::RESTART) {
    delay(150);
    ESP.restart();
  }
  markUiDirty();
  return result != BackupUsb::NOT_MINE;
}

// ---------- kopie na microSD ----------
SdCardFiles cardFiles;
BackupCard backupCard(cardFiles);
static int8_t copyPage = -1;  // -1 zamkniete, 0 lista, 1.. wybrana kopia
static StrId copyNote = STR_COUNT;

struct BackupBuffer {
  uint8_t *data = BACKUP_PLATFORM.allocate(backup_image::MAX_BYTES);
  ~BackupBuffer() { if (data) BACKUP_PLATFORM.release(data); }
};

// Raz dziennie przy zgaszonym ekranie: zapis NVS i karta zatrzymuja petle na ulamek sekundy.
static void backupCardTick(uint32_t now) {
  static uint32_t offSince = 0;
  if (!screenOff) offSince = now;
  if (!sdReady || !screenOff || now - offSince < 20000UL || pet.awaitingStarter()) return;
  const uint32_t clock = rtcEpoch();
  if (!backupCard.worthChecking(clock)) return;
  backupCard.postpone(clock, BackupCard::RETRY);
  BackupBuffer file, check;
  if (!file.data || !check.data) return;
  backupCard.scan(file.data);
  if (!backupCard.due(clock)) return;
  adventure.flush();
  const size_t n = backupUsb.buildFile(file.data);
  if (!n) return;
  const bool ok = backupCard.save(file.data, n, clock, check.data);
  Serial.printf("BACKUP card %s %u\n", ok ? "saved" : "FAILED", (unsigned)n);
  if (ok) backupCard.postpone(clock, BackupCard::DAY / 4);
}

static void openCopies() {
  BackupBuffer buffer;
  if (buffer.data) backupCard.scan(buffer.data);
  copyPage = 0;
  copyNote = STR_COUNT;
}

static void restoreCopy() {
  adventure.flush();
  BackupBuffer buffer;
  const size_t n = buffer.data ? backupCard.load((uint8_t)(copyPage - 1), buffer.data) : 0;
  const char *why = n ? backupUsb.restoreFile(buffer.data, n) : "damaged";
  if (!why) {
    delay(150);
    ESP.restart();
  }
  Serial.printf("BACKUP card restore %s\n", why);
  copyNote = !strcmp(why, "busy") ? S_SWAP_NO : !strcmp(why, "box-full") ? S_PBX_FULL : S_RESTORE_FAILED;
  sfxPlay(SFX_DENY);
}

static void copiesTap(int16_t x, int16_t y) {
  if (pages::back.hit(x, y) || (copyPage && balls::cancel.hit(x, y))) {
    copyPage = copyPage ? 0 : -1;
    copyNote = STR_COUNT;
  } else if (!copyPage) {
    for (int i = 0; i < BackupCard::SLOTS; i++)
      if (backupCard.copy(i).valid && card_copies::row(i).hit(x, y)) copyPage = i + 1;
  } else return;
  clockDirty = true;
  lockTouchBrief();
  sfxPlay(SFX_TAP);
}

static void wipeEverything() {
  pokebox.begin();
  Serial.printf("POKEBOX wipe %s\n", pokebox.format() ? "ok" : "skipped");
  backupNvs.clear();
  // dziennik na koncu: zanik zasilania w trakcie WIPE dokonczy przywracanie, zamiast uruchomic mieszanke
  Serial.printf("BACKUP wipe %s\n", backupStore.clear() ? "ok" : "failed");
  Serial.println("DONE");
  delay(100);
  ESP.restart();
}

// Konczy przywracanie zaczete przed restartem. Gdy nie da sie ani wpisac kopii, ani wrocic do starego
// stanu, gra nie startuje: zapis bylby mieszanka dwoch zapisow.
static void runPendingRestore() {
  backupStore.begin();
  if (backupStore.phase() == BackupStore::IDLE) return;
  showRestoreScreen(S_RESTORING, S_KEEP_POWER);
  const esp_reset_reason_t reason = esp_reset_reason();
  const bool crashed = reason == ESP_RST_PANIC || reason == ESP_RST_INT_WDT || reason == ESP_RST_TASK_WDT || reason == ESP_RST_WDT;
  uint8_t *buffer = BACKUP_PLATFORM.allocate(backup_image::MAX_BYTES);
  const auto result = buffer ? backupStore.runPending(buffer, crashed) : BackupStore::BOOT_FAILED;
  if (buffer) BACKUP_PLATFORM.release(buffer);
  Serial.printf("BACKUP restore %s last=%u\n", result == BackupStore::BOOT_RESTART ? "done" : "FAILED", (unsigned)backupStore.last());
  if (result != BackupStore::BOOT_FAILED) {
    delay(50);
    ESP.restart();
  }
  showRestoreScreen(S_RESTORE_FAILED, S_CONNECT_PC);
  backupUsb.setFailed();
  for (;;) {
    if (Serial.available()) {
      String line = Serial.readStringUntil('\n');
      line.trim();
      if (line == "WIPE") wipeEverything();
      backupSerialCommand(line);
    }
    backupUsb.tick(millis());
    delay(10);
  }
}

void setup() {
  Serial.setRxBufferSize(8192);  // la transferencia a SD llega en bloques de 2 KB
  Serial.begin(115200);
  // CRITICO: sin esto, Serial.print BLOQUEA el juego cuando no hay un
  // monitor serie abierto en el host (el bufer TX del USB CDC se llena
  // y nadie lo vacia) -> con timeout 0 los mensajes se descartan
  Serial.setTxTimeoutMs(0);
  Serial.printf("TamaPoke fw v%s\n", FW_VERSION);
  loadLang();
  Wire.begin(IIC_SDA, IIC_SCL);
  // CST9217 (tactil), AXP2101 (PMU) y PCF85063 (RTC) comparten este bus I2C.
  // Red de seguridad para PMU/RTC (SensorLib NO respeta este timeout en el
  // tactil; el cuelgue del tactil dormido se resuelve gateando por INT, ver
  // handleTouch).
  Wire.setTimeOut(50);

  // CRITICO: encender la alimentacion del panel (BLDO1=OLED VDD 3.3V) ANTES de
  // inicializar el display. Si el PMU se reseteo (drenaje total), este rail
  // queda OFF y la pantalla se ve negra aunque el resto de la placa funcione.
  pmuEnablePanel();

  // QSPI a 80MHz (por defecto 40): el flush del framebuffer es el cuello de
  // botella del fps (~56ms a 40MHz). Si el panel mostrara basura, bajar a 40M.
  if (!gfx->begin(80000000)) Serial.println("gfx->begin() fallo");
  pen.pixels=gfx->getFramebuffer();
  panel->setBrightness(180);

  touch.setPins(TP_RESET, TP_INT);
  bool touchOk = false;
  for (int i = 0; i < 3 && !touchOk; i++) {  // a veces falla al primer intento
    touchOk = touch.begin(Wire, 0x5A, IIC_SDA, IIC_SCL);
    if (!touchOk) delay(150);
  }
  if (!touchOk) Serial.println("CST9217 no detectado");
  // begin() deja el chip en modo comando (lee la identidad y no sale);
  // hace falta un reset por hardware para que vuelva a reportar toques
  touch.reset();
  touch.setMaxCoordinates(LCD_WIDTH, LCD_HEIGHT);
  touch.setMirrorXY(true, true);  // el panel esta montado girado 180 grados
  // INT activo-bajo: salta cuando hay datos. Gatea las lecturas I2C (ver loop)
  pinMode(TP_INT, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(TP_INT), touchIsr, FALLING);

  backupNvs.begin("tamapoke", false);
  backupJournal.begin("tpbackup", false);
  pokeboxMarker.begin("pokebox", false);
  runPendingRestore();  // przed wczytaniem gry
  pet.begin();
  petTeam.begin();  // zaraz po pet.begin(): konczy ewentualnie przerwana wymiane druzyny
  pokebox.begin();  // po petTeam.begin(): druzyna i aktywny sa zrodlem prawdy przy duplikatach
  adventure.begin();
  unsigned pbxDup = pokebox_transfer::reconcile(petTeam, pokebox);
  Serial.printf("POKEBOX state=%u count=%u dup=%u\n", (unsigned)pokebox.state(), (unsigned)pokebox.count(), pbxDup);
  Serial.printf("SAVE %s spec=%d lv=%u wins=%u losses=%u streak=%u\n",
                pet.saveLoadedFromNvs ? "loaded" : "created",
                pet.speciesId, pet.level(), pet.battleWins, pet.battleLosses, pet.battleStreak);
  sdBegin();
  thumbs.load();
  if (!thumbs.loaded && !asset_pack::ready()) {  // wgrano sama aplikacje, bez piatego pliku
    snprintf(petEventMsg, sizeof(petEventMsg), "%s", W(W_NO_GRAPHICS));
    petEventFeedbackUntil = millis() + 15000;
  }

  // reloj real: aplica el tiempo que estuvo apagado
  rtcBegin();
  batBegin();
  pwrSetup();
  uint32_t e = rtcEpoch();
  if (e == 0) {
    // RTC sin hora: sigue desde la ultima guardada, asi las fechas del juego no saltan atras
    rtcSetEpoch(max(pet.savedClock(), CLOCK_START));
    e = rtcEpoch();
    Serial.println("RTC sin hora: sembrado, sin progresion offline esta vez");
  }
  pet.syncClock(e);
  loadPowerSave();
  imuBegin();

  audioBegin();  // ES8311 + I2S + amplificador (suena un jingle de arranque)

  lastInteract = millis();
}

// carga/descarga el sprite de SD cuando cambia la especie
void ensureMon() {
  if (pet.speciesId == monFor && monShinyFor == pet.shiny && !sdDirty) return;
  sdDirty = false;
  monFor = pet.speciesId;
  monShinyFor = pet.shiny;
  mon.unload();
  pmd.unload();
  beh.x = beh.targetX = 233;
  beh.mode = 0;
  beh.until = 0;
  if (pet.speciesId >= 1 && pet.speciesId <= PET_COUNT) {
    pmd.load(pet.speciesId, pet.shiny);          // principal: PMD
    if (!pmd.loaded) mon.load(pet.speciesId, pet.shiny);  // respaldo: B/N
  }
}

bool mainScreenReadyForAmbientSound() {
  if (audioMode() != SOUND_FULL || screenOff || dimStage > 0) return false;
  if (pet.awaitingStarter() || pet.isEgg() || pet.sleeping || pet.ceremony) return false;
  if (battleOpen || gameOpen || gameMenuOpen || sackOpen || cardOpen || galleryOpen || kbOpen || clockOpen || helpOpen) return false;
  if (feedMenuUntil || confirmUntil || choiceKind || bathUntil || wildPromptUntil || petEventUntil) return false;
  if (pet.evolving() || pet.wantEvolveButton() || pet.canRunawayNow() || pet.wantFarewellButton()) return false;
  return true;
}

void maybePlayAmbientSound(uint32_t now) {
  if (!mainScreenReadyForAmbientSound()) {
    nextAmbientSoundAt = now + 9000;
    return;
  }
  if (nextAmbientSoundAt == 0) nextAmbientSoundAt = now + 8000 + random(8000);
  if (deadlineActive(now, nextAmbientSoundAt)) return;
  uint8_t r = (uint8_t)random(3);
  sfxPlay(r == 0 ? SFX_HEART : (r == 1 ? SFX_EVENT_SPARKLE : SFX_MENU));
  nextAmbientSoundAt = now + 8000 + random(8000);
}

uint16_t renderIntervalMs() {
  if (screenOff) return 5000;
  if (releaseHold.holding()) return 80;  // plynny pasek
  if (battleAnim.active(millis())) return 50;
  if (pvpAppActive()) return pvpAppRenderIntervalMs();
  if (starterEast || (cardOpen && cardPage == ADV_PAGE && advMode == ADV_EAST)) return dimStage ? 320 : 100;
  if (catchRing.active) return 50;
  if (battleOpen) return battleResolved ? 320 : 190;
  if (chessOpen()) return dimStage ? 320 : chessGame->summary() && !chessAtTable ? 180 : 40;  // the board is drawn only after a change
  if (gameOpen && gameMode>=5) return arcade.phase==training::Playing ? 40 : 180;
  if (gameOpen || sackOpen) return 115;
  if (galleryOpen || cardOpen || kbOpen || clockOpen || helpOpen || gameMenuOpen) return powerSave ? 650 : 320;
  if (!powerSave) return 100;
  if (dimStage >= 2) return 650;
  if (dimStage >= 1) return 350;
  return 180;
}

bool lightSleepAllowed(uint32_t now) {
  if (pvpAppRadioOn() || chessLink.active()) return false;  // radio never enters light sleep
  if (!powerSave || usbPresent() || audioBusy() || Serial.available()) return false;
  if (!screenOff && dimStage == 0) return false;
  if (!screenOff && now - lastInteract < 1500UL) return false;
  if (wasPressed || gTouchIrq || deadlineActive(now, ignoreTouchUntil)) return false;
  const bool chessWaits = chessOpen() && !chessGame->thinking();  // an idle game may sleep between touches
  if ((gameOpen && !chessWaits) || sackOpen || battleOpen || bathUntil) return false;
  if (pet.awaitingStarter() || feedMenuUntil || confirmUntil || choiceKind || wildPromptUntil || petEventUntil) return false;
  if (pet.evolving() || pet.ceremony || pet.eating() || pet.showHeart()) return false;
  if (galleryOpen || cardOpen || (kbOpen && !screenOff) || clockOpen || helpOpen || gameMenuOpen) return false;  // zgaszony ekran z otwarta klawiatura (nick) tez spi
  return true;
}

uint16_t lightSleepMs(uint32_t now) {
  if (!lightSleepAllowed(now)) return 0;
  uint16_t maxMs = screenOff ? 750 : (dimStage >= 2 ? 300 : 180);
  // Die Software-Schritterkennung braucht auch bei dunklem Display regelmaessige
  // Rohwerte. Kurze Light-Sleep-Intervalle erhalten sie ohne Dauer-Rendering.
  if (imuOk() && maxMs > 70) maxMs = 70;
  uint16_t ri = renderIntervalMs();
  uint32_t sinceRender = now - lastRender;
  if (sinceRender < ri) {
    uint32_t untilRender = ri - sinceRender;
    if (untilRender < maxMs) maxMs = untilRender;
  }
  if (maxMs < 40) return 0;
  return maxMs;
}

void maybeLightSleep(uint32_t now) {
  uint16_t ms = lightSleepMs(now);
  if (!ms) return;

  esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
  esp_sleep_enable_timer_wakeup((uint64_t)ms * 1000ULL);
  esp_sleep_enable_ext0_wakeup((gpio_num_t)TP_INT, 0);
  esp_light_sleep_start();

  if (digitalRead(TP_INT) == LOW || esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_EXT0) {
    gTouchIrq = true;
  }
}

void loop() {
  uint32_t now = millis();
  if(exchangeGame.active()) {
    lastInteract=now;
    auto before=exchangeGame.state();
    auto uid=exchangeGame.take().uid;
    exchangeGame.tick(now);
    if(exchangeGame.testing()) handleSerial();
    else {
      if(before!=exchangeGame.state() && exchangeGame.state()==Trade::Success)
        adventure.note(ALBUM_TRADE,exchangeGame.take().speciesId);
      if(before!=exchangeGame.state() || uid!=exchangeGame.take().uid) {
        cardDirty=true;
        lockTouchBrief(350);
      }
      if(cardDirty) {
        renderExchange();
        flushStampedFrame();
        cardDirty=false;
      }
      handleTouch();
    }
    if(!exchangeGame.active()) cardDirty=true;  // zapomniany ekran wymiany sam wylaczyl radio
    delay(3);
    return;
  }
  if (partyLoop(now)) {
    delay(3);
    return;
  }
  uint32_t loopStart = now;
  bool petChanged = pet.update(now);
  if (petChanged && cardOpen && cardPage != 7) cardDirty = true;

  // avisa con un sonido cuando el bicho pasa a estar listo para evolucionar
  // (incluye el caso de cumplir al despertar). canEvolveNow es false durmiendo.
  static bool wasEvoReady = false;
  bool evoReady = pet.wantEvolveButton();
  if (evoReady && !wasEvoReady) sfxPlay(SFX_MEDAL);
  wasEvoReady = evoReady;
  // aviso sombrio cuando el bicho esta a punto de escaparse por abandono
  static bool wasRunReady = false;
  bool runReady = pet.canRunawayNow();
  if (runReady && !wasRunReady) sfxPlay(SFX_DENY);
  wasRunReady = runReady;

  maybeAskTrainerName();
  handleTouch();
  if (catchRing.active) updateCatchRing(millis(),false);
  chessTick(millis());
  pet.maintainCare();
  handleSerial();
  backupUsb.tick(millis());
  pvpAppUpdate(now);
  if (pvpAppActive()) {
    cardDirty = true;
    if (pvpAppKeepAwake()) lastInteract = now;
  }
  if (!cardOpen && pvpAppRadioOn()) pvpAppForceStop(now);  // card closed by another path
  ensureMon();
  setPowerCacheInterval(powerSave ? 10000UL : 2000UL);
  pet.ensureDailyGoals();
  if (!maybeOfferStepEncounter(now)) maybeOfferWildEncounter(now);
  maybeOfferPetEvent(now);
  maybeOfferMorning(now);
  maybePlayAmbientSound(now);

  uint16_t imuMs = screenOff ? 70 : (dimStage ? 60 : 40);
  imuPoll(now, imuMs);
  uint32_t stepsBefore = pet.stepsToday;
  uint32_t stepDayBefore = pet.stepDay;
  uint16_t walked = imuTakeSteps();
  // Die Erkennung filtert bereits Einzelstoesse und verlangt Geh-Rhythmus.
  // Deshalb auch direkt nach dem Abziehen von USB zaehlen: Der gecachte
  // VBUS-Status kann sonst bis zu zehn Sekunden echte Schritte verwerfen.
  if (walked) {
    pet.applyWalk(walked, rtcEpoch());
    trackStepEncounter(walked);
    if (adventure.walk(walked)) {
      sfxPlay(SFX_EXPEDITION_FOUND);
      snprintf(petEventMsg, sizeof(petEventMsg), "%s", W(W_EGG_READY));
      petEventFeedbackUntil = now + 4000;
    }
    if (cardOpen && (cardPage == 7 || cardPage == 9 || cardPage == ADV_PAGE)) cardDirty = true;
  }
  if ((pet.stepsToday != stepsBefore || pet.stepDay != stepDayBefore) &&
      cardOpen && cardPage == 8) cardDirty = true;
  if (imuShakeEdge() && !screenOff) {
    if (pet.isEgg()) {
      eggWiggleUntil = now + 450;
      sfxPlay(SFX_TAP);
    } else if (mainScreenReadyForShake()) {
      lastInteract = now;
      if (pmd.has(PMD_POSE)) {
        beh.mode = 2;
        beh.act = PMD_POSE;
        beh.t0 = now;
        beh.until = now + pmdActTotalMs(pmd.acts[PMD_POSE]);
      }
      if (pet.applyShake()) {
        if (audioMode() == SOUND_FULL) speciesChirpPlay(pet.speciesId, true);
        else sfxPlay(SFX_HEART);
        snprintf(petEventMsg, sizeof(petEventMsg), "%s", T(S_HAPPY_FB));
        petEventFeedbackUntil = now + 1600;
      } else {
        sfxPlay(SFX_TAP);
      }
    }
  }

  // Die Expeditionskarte bleibt sonst als statischer Screen stehen. Ein
  // sekundenweises Dirty-Render ist nur aktiv, waehrend ihr Countdown sichtbar ist.
  static uint32_t lastExpeditionCardTick = 0;
  if (cardOpen && cardPage == 7 && now - lastExpeditionCardTick >= 1000UL) {
    lastExpeditionCardTick = now;
    cardDirty = true;
  }

  // pulsacion corta del PWR: pantalla on/off
  static uint32_t lastPwr = 0;
  if (now - lastPwr > 250) {
    lastPwr = now;
    if (pwrShortPressed() && !pvpAppKeepAwake()) {  // PWR does not blank the screen in a PvP fight
      bool wasOff = screenOff;
      screenOff = !screenOff;
      if (!screenOff) {
        lastInteract = now;
        if (wasOff) {
          ignoreTouchUntil = now + 900;
          swallowGesture = true;
          wasPressed = false;
        }
      }
    }
  }

  updateBrightness();

  // vuelca el autoguardado periodico SOLO con la pantalla atenuada/apagada o
  // durmiendo: la escritura a NVS congela ~1s ambos cores (caché de flash off),
  // y aqui no hay animacion que se corte ni dedo esperando respuesta. Con 90s
  // de inactividad la pantalla ya atenua, asi que se vuelca enseguida; el uso
  // activo persiste igual por los guardados de cada accion (comer/jugar/...).
  if ((pet.savePending() || adventure.flushDue()) && !pvpAppActive() && (screenOff || dimStage >= 1 || pet.sleeping)) {
    pet.flushSave();
    adventure.flush();
  }

  backupCardTick(now);

  static bool wasEvolving = false;
  if (pet.evolving() && !wasEvolving) adventure.note(ALBUM_EVOLVE, pet.speciesId);
  wasEvolving = pet.evolving();
  static uint32_t lastGoals = 0;
  if (now - lastGoals > 5000 && !deadlineActive(now, petEventFeedbackUntil) && mainScreenReadyForWild()) {
    lastGoals = now;
    const Goal g = adventure.checkGoals();
    if (g != GOAL_COUNT) {
      snprintf(petEventMsg, sizeof(petEventMsg), "%s: %s", W(W_A_GOAL), W(advui::goalText(g)));
      petEventFeedbackUntil = now + 3500;
      sfxPlay(SFX_MEDAL);
    }
  }

  // anota la hora real cada 30 s (se persiste en cada save del juego)
  static uint32_t lastClock = 0;
  uint32_t clockPollMs = powerSave ? 60000UL : 30000UL;
  if (now - lastClock > clockPollMs) {
    lastClock = now;
    uint32_t e = rtcEpoch();
    if (e) pet.noteClock(e);
  }

  static bool expeditionWasActive = false;
  bool expeditionActiveNow = pet.expeditionActive(pet.lastSeenEpoch);
  if (expeditionWasActive && !expeditionActiveNow && pet.expeditionEndEpoch) {
    sfxPlay(SFX_EXPEDITION_FOUND);
    if (cardOpen && cardPage == 7) cardDirty = true;
  }
  expeditionWasActive = expeditionActiveNow;

  // latido de salud cada 5 min (para el soak test; se descarta si no hay monitor)
  static uint32_t lastHealth = 0;
  uint32_t healthMs = powerSave ? 600000UL : 300000UL;
  if (now - lastHealth > healthMs) {
    lastHealth = now;
    Serial.printf("HEALTH up=%lus heap=%u min=%u rMax=%lums lMax=%lums screen=%s\n",
                  (unsigned long)(now / 1000), ESP.getFreeHeap(), ESP.getMinFreeHeap(),
                  (unsigned long)perfRenderMaxMs, (unsigned long)perfLoopMaxMs, screenName());
    perfRenderMaxMs = 0;
    perfLoopMaxMs = 0;
  }

  // Juego/combate usan intervalos conservadores para que el redibujado no pise
  // el envio DMA del frame anterior; las pantallas estaticas se saltan si no
  // estan "dirty".
  pet.maintainCare();
  if (now - lastRender >= renderIntervalMs()) {
    if (cardOpen && cardPage == ADV_PAGE && advMode == ADV_EAST) cardDirty = true;
    lastRender = now;
    uint32_t rt0 = millis();
    render();
    perfRenderLastMs = millis() - rt0;
    if (perfRenderLastMs > perfRenderMaxMs) perfRenderMaxMs = perfRenderLastMs;
    perfRenderCount++;
  }

  maybeLightSleep(millis());
  perfLoopLastMs = millis() - loopStart;
  if (perfLoopLastMs > perfLoopMaxMs) perfLoopMaxMs = perfLoopLastMs;
  lastLoopStart = loopStart;
}

// brillo segun sueno + inactividad (proteccion del AMOLED)
void updateBrightness() {
  // los eventos visibles despiertan la pantalla solos
  if (pet.evolving() || pet.ceremony || pet.eating() || pet.showHeart()) {
    lastInteract = millis();
  }
  dimStage = displayDimStage(lastInteract);
  uint8_t target = pet.sleeping ? 25 : (usbPresent() ? 180 : 145);
  if (dimStage == 1) target = pet.sleeping ? 10 : 60;
  else if (dimStage == 2) target = 8;
  if (screenOff) target = 0;
  static uint8_t current = 255;
  if (target != current) {
    current = target;
    panel->setBrightness(target);
  }
}

// ---------- consola serie (provision de SD + depuracion) ----------

void handleSerial() {
  if (!Serial.available()) return;
  String line = Serial.readStringUntil('\n');
  line.trim();
  if (line.length() == 0) return;
#ifdef TAMAPOKE_SCREEN_CAPTURE
  if(line=="TRADECHECK") {
    // Preflight only. No tick, packets, confirmation or writes.
    bool ok=false;
    if(!exchangeGame.active() && !exchangeGame.pending() && !pvpAppActive() &&
       !pvpAppRadioOn() && !battleOpen && !catchRing.active && !wildPromptUntil) {
      for(int i=0;i<TEAM_SIZE;++i) if(petTeam.occupied(i)) {
        ok=exchangeGame.begin(i,esp_random(),millis());
        if(ok) exchangeGame.close();
        break;
      }
    }
    Serial.printf("ready=%d sleeping=%d pending=%d\n",ok,pet.sleeping,exchangeGame.pending());
    Serial.println("DONE");
    return;
  }
  if(line=="TRADETEST A" || line=="TRADETEST B") {
    bool idle=!battleOpen && !pvpAppActive() && !pvpAppRadioOn() && !catchRing.active &&
        !exchangeGame.active() && !exchangeGame.pending() && (cardOpen || !strcmp(screenName(),"main"));
    bool ok=idle && exchangeGame.begin(0,esp_random(),millis(),line.endsWith("A")?396:DEX_COUNT);
    Serial.println(ok?"TEST START":"BUSY");
    Serial.println("DONE");
    return;
  }
  if(line=="TRADEINFO") {
    Serial.printf("trial=%d state=%d active=%d sent=%d received=%d pending=%d\n",
      exchangeGame.testing(),exchangeGame.state(),exchangeGame.active(),exchangeGame.give().speciesId,
      exchangeGame.take().speciesId,exchangeGame.pending());
    Serial.println("DONE");
    return;
  }
#endif
  if(exchangeGame.active() || party.active()) return;
  if (backupSerialCommand(line)) return;
  if (sdSerialCommand(line)) return;
#ifdef TAMAPOKE_SCREEN_CAPTURE
  // Render the actual starter pages on USB without choosing a starter or writing a save.
  bool regionFrame=line.startsWith("FRAME REGION ");
  if (line == "FRAME" || regionFrame) {
    if (regionFrame) {
      int page=line.substring(13).toInt();
      if(page<1 || page>east::startPages || battleOpen || pvpAppActive() ||
         (!pet.awaitingStarter() && strcmp(screenName(),"main")!=0)) {
        Serial.println("BUSY");
        return;
      }
      uint8_t oldPage=starterPage;
      starterPage=page-1;
      starterDirty=true;
      renderStarterRegionSelect();
      starterPage=oldPage;
      starterDirty=keyboardDirty=uiDirty=true;
    } else if (screenOff || catchRing.active || (!battleOpen && !hats.active && strcmp(screenName(),"main") != 0 && strcmp(screenName(),"starter") != 0)) {
      Serial.println("BUSY");
      return;
    }
    Serial.setTxTimeoutMs(500);
    Serial.println("RGB565 466 466");
    const auto *pixels = (const uint8_t *)gfx->getFramebuffer();
    const size_t bytes = LCD_WIDTH * LCD_HEIGHT * sizeof(uint16_t);
    for (size_t pos=0; pos<bytes;) {
      size_t chunk = bytes-pos > 4096 ? 4096 : bytes-pos;
      if (Serial.write(pixels+pos,chunk) != chunk) break;
      pos += chunk;
    }
    Serial.flush();
    Serial.setTxTimeoutMs(0);
    return;
  }
#endif
#ifdef TAMAPOKE_LOCAL_TEST
  if (pvpDiagCommand(line)) { markUiDirty(); return; }  // T4.0 measurement commands
#endif

  // Browser save backup protocol: SAVEGET -> "SAVE <bytes>" + hex data + DONE;
  // SAVEPUT <bytes> -> OK + raw data -> DONE and reboot. The Pet checksum
  // rejects altered or incomplete snapshots before NVS is changed.
  if (line == "SAVEGET") {
    uint8_t backup[Pet::BACKUP_MAX_BYTES];
    size_t size = pet.exportBackup(backup, sizeof(backup));
    if (!size) { Serial.println("ERR"); return; }
    // Normal game logs must never block when no terminal is open, hence setup
    // uses a zero TX timeout. A backup is requested by a connected browser,
    // so temporarily wait for its complete (hex) response instead of dropping it.
    Serial.setTxTimeoutMs(1500);
    Serial.printf("SAVE %u\n", (unsigned)size);
    Serial.print("SAVEHEX ");
    static const char HEX_CHARS[] = "0123456789ABCDEF";
    for (size_t i = 0; i < size; ++i) { Serial.print(HEX_CHARS[backup[i] >> 4]); Serial.print(HEX_CHARS[backup[i] & 15]); }
    Serial.println();
    Serial.println("DONE");
    Serial.flush();
    Serial.setTxTimeoutMs(0);
    return;
  }
  if (line.startsWith("SAVEPUT ")) {
    uint32_t size = (uint32_t)line.substring(8).toInt();
    if (size == 0 || size > Pet::BACKUP_MAX_BYTES) { Serial.println("ERR"); return; }
    if (petTeam.journalPending()) { Serial.println("ERR"); return; }  // niedokonczona zamiana lub wymiana
    uint8_t backup[Pet::BACKUP_MAX_BYTES];
    Serial.println("OK");
    Serial.setTimeout(6000);
    size_t got = Serial.readBytes(backup, size);
    Serial.setTimeout(1000);
    adventure.flush();
    if (got != size || !pet.importBackup(backup, size)) { Serial.println("ERR"); return; }
    Serial.println("DONE");
    delay(150);
    ESP.restart();
    return;
  }

  if (line == "PERF") {
    Serial.printf("screen=%s render=%lums max=%lums count=%lu skip=%lu loop=%lums loopMax=%lums interval=%u dirty ui=%d card=%d clock=%d help=%d kb=%d menu=%d battle=%d gallery=%d\n",
                  screenName(),
                  (unsigned long)perfRenderLastMs, (unsigned long)perfRenderMaxMs,
                  (unsigned long)perfRenderCount, (unsigned long)perfRenderSkipCount,
                  (unsigned long)perfLoopLastMs, (unsigned long)perfLoopMaxMs,
                  renderIntervalMs(), uiDirty, cardDirty, clockDirty, helpDirty,
                  keyboardDirty, gameMenuDirty, battleDirty, galleryDirty);
    perfRenderMaxMs = 0;
    perfLoopMaxMs = 0;
    Serial.println("DONE");
  } else if (line == "CHESS") {
    const uint32_t took = chessWorker.lastMillis();
    const chess::SearchResult last = chessGame ? chessGame->lastReply() : chess::SearchResult{};
    Serial.printf("open=%d thinking=%d depth=%u nodes=%lu ms=%lu nps=%lu stack=%lu heap=%u internal=%u\n",
                  chessOpen(), chessOpen() && chessGame->thinking(), last.depth,
                  (unsigned long)last.nodes, (unsigned long)took,
                  (unsigned long)(took ? last.nodes * 1000ULL / took : 0),
                  (unsigned long)chessWorker.freeStack(), ESP.getFreeHeap(),
                  (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
    Serial.println("DONE");
  } else if (line == "HATCH") {
    pet.eggTap(); pet.eggTap(); pet.eggTap();
    Serial.println("DONE");
  } else if (line.startsWith("SPEC ")) {
    int n = line.substring(5).toInt();
    if (n >= 1 && n <= DEX_COUNT) {
      pet.prevSpeciesId = pet.speciesId;
      pet.speciesId = n;
      Serial.printf("especie #%d %s\n", n, DEX_TBL[n].name);
    }
    Serial.println("DONE");
  } else if (line.startsWith("LVL ")) {
    pet.ageMinutes = (uint32_t)line.substring(4).toInt() * MINUTES_PER_LEVEL;
    Serial.println("DONE");
  } else if (line.startsWith("TIME ")) {
    uint32_t e = (uint32_t)line.substring(5).toInt();
    rtcSetEpoch(e);
    pet.setClock(e);
    Serial.printf("rtc=%u\n", rtcEpoch());
    Serial.println("DONE");
  } else if (line.startsWith("RTCSET ")) {  // solo RTC (simular apagados en pruebas)
    rtcSetEpoch((uint32_t)line.substring(7).toInt());
    Serial.printf("rtc=%u\n", rtcEpoch());
    Serial.println("DONE");
  } else if (line == "TIME") {
    Serial.printf("rtc=%u\n", rtcEpoch());
    Serial.println("DONE");
  } else if (line == "GAL") {
    galleryFromBox=false;
    galleryOpen = !galleryOpen;
    galleryDetail = 0;
    galleryDirty = true;
    if (!galleryOpen) galleryPmd.unload();
    Serial.println("DONE");
  } else if (line == "EGGS") {
    // simula 20 tiradas de huevo (no cambia el estado del juego)
    for (int i = 0; i < 20; i++) {
      int16_t d = pet.pickEggSpecies();
      Serial.printf("%d:%s(r%u) ", d, DEX_TBL[d].name, DEX_TBL[d].rarity);
    }
    Serial.println();
    Serial.println("DONE");
  } else if (line == "SHINY") {  // alterna shiny del actual (pruebas)
    pet.shiny = !pet.shiny;
    Serial.printf("shiny=%d\n", pet.shiny);
    Serial.println("DONE");
  } else if (line.startsWith("NICK ")) {
    pet.rename(line.substring(5).c_str());
    Serial.printf("nick=%s\n", pet.nick);
    Serial.println("DONE");
  } else if (line == "CAREDAY") {  // simula un dia nuevo cuidado (pruebas)
    pet.setClock(pet.lastSeenEpoch + 86400);
    pet.caress();
    Serial.printf("streak=%u bond=%u medals=0x%X\n", pet.streak, pet.bond, pet.medals);
    Serial.println("DONE");
  } else if (line == "BYE") {
    pet.startFarewell();
    Serial.println("DONE");
  } else if (line == "RUN") {
    pet.startRunaway();
    Serial.println("DONE");
  } else if (line == "BEEP") {
    sfxPlay(SFX_HATCH);  // prueba de audio
    Serial.println("DONE");
  } else if (line == "ABANDON") {
    pet.dbgRunawayReady();  // fuerza el estado "lista para escaparse" (test del boton)
    Serial.println("DONE");
  } else if (line == "WIPE") {
    wipeEverything();  // zapis gry na koncu: zanik zasilania nie zostawi starego Pokeboksu przy nowej grze
  } else if (line == "REG") {
    Serial.printf("pokedex %u/%u:", pet.registeredCount(), DEX_COUNT);
    for (int i = 1; i <= DEX_COUNT; i++)
      if (pet.isRegistered(i)) Serial.printf(" %d", i);
    Serial.println();
    Serial.println("DONE");
#ifdef TAMAPOKE_LOCAL_TEST
  } else if (line.startsWith("TESTMON ")) {
    int split = line.indexOf(' ', 8);
    int n = line.substring(8, split < 0 ? line.length() : split).toInt();
    int shinyFlag = split < 0 ? 0 : line.substring(split + 1).toInt();
    if (n >= 1 && n <= DEX_COUNT) {
      pet.prevSpeciesId = pet.speciesId;
      pet.speciesId = n;
      pet.shiny = shinyFlag != 0;
      pet.sleeping = false;
      pet.ceremony = CER_NONE;
      markUiDirty();
      Serial.printf("testmon #%d %s shiny=%d\n", n, DEX_TBL[n].name, pet.shiny);
    }
    Serial.println("DONE");
  } else if (line.startsWith("TESTEVO ")) {
    int split = line.indexOf(' ', 8);
    int source = line.substring(8, split < 0 ? line.length() : split).toInt();
    int target = split < 0 ? 0 : line.substring(split + 1).toInt();
    if (source >= 1 && source <= DEX_COUNT) {
      pet.speciesId = source;
      pet.prevSpeciesId = -1;
      pet.sleeping = false;
      pet.ceremony = CER_NONE;
      pet.resetEvolutionDeferral();
      pet.careMistakes = 0;
      uint8_t requiredLevel = pet.evolutionRequiredLevelFor(target);
      pet.ageMinutes = (uint32_t)(requiredLevel > 0 ? requiredLevel - 1 : 0) * MINUTES_PER_LEVEL;
      pet.fullness = pet.joy = pet.energy = pet.hygiene = 80;
      pet.bond = 60;
      pet.trAtk = pet.trDef = pet.trSpe = 0;
      uint32_t testEpoch = 1767225600UL + 12UL * 3600UL;
      if (target == 197) testEpoch += 9UL * 3600UL;
      pet.setClock(testEpoch);
      if (source == 236) {
        if (target == 106) pet.trAtk = 80;
        else if (target == 107) pet.trDef = 80;
        else pet.trAtk = pet.trDef = 40;
      }
      markUiDirty();
      Serial.printf("testevo #%d -> #%d level=%u bond=%u\n", source, target,
                    pet.level(), pet.bond);
    }
    Serial.println("DONE");
  } else if (line == "CAUGHT") {
    Serial.printf("caught %u/%u:", pet.caughtCount(), DEX_COUNT);
    for (int i = 1; i <= DEX_COUNT; i++)
      if (pet.isCaught(i)) Serial.printf(" %d", i);
    Serial.println();
    Serial.println("DONE");
  } else if (line.startsWith("CAUGHT ")) {
    int n = line.substring(7).toInt();
    if (n < 1 || n > DEX_COUNT) n = pet.speciesId;
    if (n >= 1 && n <= DEX_COUNT) {
      pet.registerCaught((int16_t)n);
      Serial.printf("caught #%d %s\n", n, DEX_TBL[n].name);
    }
    Serial.println("DONE");
  } else if (line.startsWith("BATTLE ")) {
    int split = line.indexOf(' ', 7);
    int n = line.substring(7, split < 0 ? line.length() : split).toInt();
    int8_t shinyOverride = -1;
    if (split >= 0) shinyOverride = line.substring(split + 1).toInt() ? 1 : 0;
    startBattleWith((int16_t)n, pet.level(), shinyOverride);
    Serial.printf("battle #%d %s shiny=%d caught=%d\n", battleDex,
                  (battleDex >= 1 && battleDex <= DEX_COUNT) ? DEX_TBL[battleDex].name : "?",
                  battleShiny, pet.isCaught(battleDex));
    Serial.println("DONE");
  } else if (line == "BATTLE") {
    startBattleWith(0, 0, -1);
    Serial.printf("battle #%d %s caught=%d\n", battleDex,
                  (battleDex >= 1 && battleDex <= DEX_COUNT) ? DEX_TBL[battleDex].name : "?",
                  pet.isCaught(battleDex));
    Serial.println("DONE");
#endif
  } else if (line == "SAVEINFO") {
    Serial.printf("fw=%s save=%s createdBoot=%d spec=%d level=%u egg=%d starter=%d age=%lu\n",
                  FW_VERSION, pet.saveLoadedFromNvs ? "loaded" : "created",
                  pet.saveCreatedThisBoot, pet.speciesId, pet.level(), pet.isEgg(),
                  pet.awaitingStarter(), (unsigned long)pet.ageMinutes);
    Serial.printf("care=%u/%u/%u/%u bond=%u weight=%u atk=%u def=%u spe=%u hat=%d fixed=%d\n",
                  pet.fullness, pet.joy, pet.energy, pet.hygiene, pet.bond, pet.weight,
                  pet.atkStat(), pet.defStat(), pet.speStat(), pet.hat, pet.statsLocked());
    Serial.printf("dex=%u thumbs=%u pmd=%d team=%u/%u caught=%u lang=%u\n",
                  DEX_COUNT, thumbs.count, pmd.loaded, petTeam.count(), TEAM_SIZE, pet.caughtCount(), (unsigned)gLang);
    if (!pet.isEgg() && pet.speciesId >= 1 && pet.speciesId <= PET_COUNT) {
      BattleStats mine = petBattleStats();
      Serial.printf("pve=%u/%u/%u moves=%u/%u\n", mine.atk, mine.def, mine.spe,
                    battleTypeMove(mine, 0), battleTypeMove(mine, 1));
    }
    Serial.printf("battle wins=%u losses=%u streak=%u best=%u nick=%s\n",
                  pet.battleWins, pet.battleLosses, pet.battleStreak,
                  pet.bestBattleStreak, pet.nick);
    Serial.printf("records ball=%u catch=%u memo=%u sack=%u\n",
                  pet.gameHi, pet.catchHi, pet.memoHi, pet.strHi);
    Serial.println("DONE");
  } else if (line == "HEALTH") {
    Serial.printf("up=%lus heap=%u min=%u sd=%d mon=%d\n",
                  (unsigned long)(millis() / 1000), ESP.getFreeHeap(),
                  ESP.getMinFreeHeap(), sdReady, pmd.loaded || mon.loaded);
    Serial.println("DONE");
  } else if (line == "STATS") {
    Serial.printf("spec=%d nv=%u com=%u fel=%u ene=%u lim=%u desc=%u sd=%d mon=%d bat=%d usb=%d rtc=%u\n",
                  pet.speciesId, pet.level(), pet.fullness, pet.joy, pet.energy,
                  pet.hygiene, pet.careMistakes, sdReady, mon.loaded,
                  batPercent(), usbPresent(), rtcEpoch());
    Serial.printf("vbat=%d chg=%d\n", batVoltageMv(), batCharging());
    Serial.printf("peso=%u fue=%u def=%u vel=%u genes=%u/%u/%u tr=%u/%u/%u baya=%d\n",
                  pet.weight, pet.atkStat(), pet.defStat(), pet.speStat(),
                  pet.geneAtk, pet.geneDef, pet.geneSpe,
                  pet.trAtk, pet.trDef, pet.trSpe, pet.berryKnown);
    Serial.printf("shiny=%d streak=%u/%u bond=%u medals=0x%X(%u) nick=%s\n",
                  pet.shiny, pet.streak, pet.bestStreak, pet.bond, pet.medals,
                  pet.totalMedals, pet.nick);
    Serial.printf("steps=%lu/%lu trail=%u shinyLuck=%u/4096 catchBonus=%u\n",
                  (unsigned long)pet.stepsToday, (unsigned long)pet.stepsTotal,
                  pet.stepTrailRank(), pet.stepShinyChancePer4096(), pet.stepCatchBonus());
    Serial.println("DONE");
  } else if (line == "IMU") {
    Serial.printf("imu=%d addr=0x%02X mag=%.2f gyro=%.0f rawPed=%lu softPed=%lu phase=%u hour=%d\n",
                  imuOk(), imuAddr(), imuLastMagG(), imuLastGyroDps(),
                  (unsigned long)imuPedometer(), (unsigned long)imuSoftwarePedometer(),
                  currentDayPhase(), sceneHour());
    Serial.println("DONE");
  } else if (line == "SHAKE") {
    bool okShake = pet.applyShake();
    Serial.printf("shake=%d joy=%u\n", okShake, pet.joy);
    Serial.println("DONE");
  } else if (line.startsWith("WALK ")) {
    uint16_t n = (uint16_t)line.substring(5).toInt();
    uint8_t gained = pet.applyWalk(n, rtcEpoch());
    Serial.printf("walk=%u today=%lu total=%lu joy=%u bond=%u\n", gained,
                  (unsigned long)pet.stepsToday, (unsigned long)pet.stepsTotal,
                  pet.joy, pet.bond);
    Serial.println("DONE");
  } else if (line == "STEPS") {
    Serial.printf("steps today=%lu total=%lu rank=%u shiny=%u/4096 catch+%u usb=%d imu=%d raw=%lu soft=%lu\n",
                  (unsigned long)pet.stepsToday, (unsigned long)pet.stepsTotal,
                  pet.stepTrailRank(), pet.stepShinyChancePer4096(), pet.stepCatchBonus(),
                  usbPresent(), imuOk(), (unsigned long)imuPedometer(),
                  (unsigned long)imuSoftwarePedometer());
    Serial.println("DONE");
  }
}

// ---------- entrada tactil ----------

bool inPetZone(int16_t x, int16_t y) {
  return x > 110 && x < 356 && y > 95 && y < 310;
}


bool inProfilePetPortrait(int16_t x, int16_t y) {
  int dx = x - CX, dy = y - 206;
  return dx * dx + dy * dy <= 76 * 76;
}

const pocket::Rect *releaseTarget();  // przycisk "przytrzymaj" widoczny teraz na ekranie albo nullptr
void releaseConfirmed();

void trackReleaseHold(uint32_t now) {
  int16_t x = 0, y = 0;
  const bool pressed = touch.getPoint(&x, &y, 1) > 0;
  gTouchIrq = false;
  if (pressed) lastInteract = now;
  const bool wasHolding = releaseHold.holding();
  const pocket::Rect *yes = releaseTarget();
  if (releaseHold.poll(now, pressed, yes && yes->hit(x, y))) releaseConfirmed();
  if (wasHolding && cardOpen) cardDirty = true;
  if (wasHolding && clockOpen) clockDirty = true;
}

// el toque se resuelve al LEVANTAR el dedo para distinguir tap de deslizar
void handleTouch() {
  static uint32_t lastPoll = 0;
  uint32_t now = millis();
  if (releaseHold.captured()) {  // przed blokadami: gest jest przejety az do podniesienia palca
    if (now - lastPoll < 20UL) return;
    lastPoll = now;
    trackReleaseHold(now);
    return;
  }
  if (deadlineActive(now, ignoreTouchUntil)) {
    gTouchIrq = false;
    wasPressed = false;
    return;
  }
  if (now - lastPoll < (powerSave && screenOff ? 80UL : 20UL)) return;  // 50 Hz activo; menos si pantalla apagada
  lastPoll = millis();
  // solo tocamos el bus si el chip aviso por INT o si el dedo sigue abajo (hay
  // que detectar el levantamiento). Leer el CST9217 dormido se colgaba ~1s y
  // congelaba el loop entero; SensorLib no respeta el timeout de Wire.
  if (!gTouchIrq && !wasPressed) return;
  gTouchIrq = false;
  int16_t x, y;
  bool pressed = touch.getPoint(&x, &y, 1) > 0;

  // Pantalla apagada por PWR: no despertar por cualquier roce accidental.
  // PWR corto sigue despertando al instante; touch requiere mantener pulsado.
  if (screenOff) {
    if (pressed && !wasPressed) {
      tX0 = tXl = x;
      tY0 = tYl = y;
      tStart = now;
      holdFired = false;
      wasPressed = true;
    } else if (pressed) {
      tXl = x;
      tYl = y;
      if (!holdFired && now - tStart >= 700UL &&
          abs(tXl - tX0) < 42 && abs(tYl - tY0) < 42) {
        screenOff = false;
        dimStage = 0;
        lastInteract = now;
        holdFired = true;
        swallowGesture = true;
        markUiDirty();
        lockTouchBrief(320);
        sfxPlay(SFX_TAP);
      }
    } else {
      wasPressed = false;
      holdFired = false;
    }
    return;
  }

  if (chessOpen()) {
    chessTouch(pressed,x,y,now);
    return;
  }

  if (gameOpen && gameMode>=5) {
    if (pressed) {
      lastInteract=now;
      if (!wasPressed && training::exitButton.hit(x,y)) {
        if (arcade.stop()) {
          finishArcade();
          return;
        }
        gameOpen=false;
        gameMenuOpen=gameMenuDirty=true;
        lockTouchBrief(240);
        return;
      }
      if (arcade.phase==training::Playing) { if (!swallowGesture) arcade.input(x,y,!wasPressed); }
      else if (!wasPressed && training::beginButton.hit(x,y)) {
        if (arcade.phase==training::Result)
          arcade.prepare(arcade.mode,imuTiltX(),imuTiltY(),gameLevel);
        arcade.start(now,imuTiltX(),imuTiltY());
        swallowGesture=true;
        sfxPlay(SFX_GAME_START);
      }
    }
    if (!pressed) swallowGesture=false;
    wasPressed=pressed;
    return;
  }

  if (catchRing.active) {
    if (pressed && !wasPressed) {
      lastInteract=now;
      swallowGesture=true;
      updateCatchRing(now,true);
    }
    wasPressed=pressed;
    return;
  }

  // saco de entrenamiento: cada toque cuenta al instante (aporrear rapido)
  if (sackOpen) {
    if (pressed && !wasPressed) {
      lastInteract = millis();
      if (y < 72) sackOpen = false;  // tocar arriba = abandonar
      else sackTap();
    }
    wasPressed = pressed;
    return;
  }

  if (pressed && !wasPressed) {  // empieza el gesto
    tX0 = tXl = x;
    tY0 = tYl = y;
    tStart = millis();
    holdFired = false;
    swallowGesture = (dimStage > 0) || screenOff;  // si estaba a oscuras, solo despierta
    screenOff = false;
    lastInteract = millis();
    const pocket::Rect *yes = releaseTarget();
    if (!swallowGesture && yes && yes->hit(x, y)) {
      if (confirmUntil) confirmUntil = millis() + RELEASE_DIALOG_MS;  // dialog nie zniknie pod palcem
      releaseHold.begin(millis());
      wasPressed = false;
      return;
    }
    if (!swallowGesture && gameOpen && gameMode == 0) {
      gameTap(x, y);         // ball: cuenta al tocar, no al soltar
      swallowGesture = true; // evita doble tap al levantar el dedo
    } else if (!swallowGesture && gameOpen && gameMode == 1) {
      catchTap(x, y);        // juego de reflejos: cuenta al tocar, no al soltar
      swallowGesture = true; // evita doble tap al levantar el dedo
    }
  } else if (pressed) {  // sigue apoyado
    tXl = x;
    tYl = y;
  } else if (wasPressed) {  // levanta el dedo: resolver gesto
    lastInteract = millis();
    int dx = tXl - tX0, dy = tYl - tY0;
    uint32_t dt = millis() - tStart;
    if (!holdFired && !swallowGesture) {
      if (abs(dx) > 80 && abs(dy) < 70 && dt < 800) onSwipe(dx > 0 ? 1 : -1);
      else if (abs(dy) > 80 && abs(dx) < 70 && dt < 800) onSwipeV(dy > 0 ? 1 : -1);
      else if (dt < 1500 && abs(dx) < 40 && abs(dy) < 40) onTap(tX0, tY0);
    }
  }
  wasPressed = pressed;
}

// deslizar vertical: abre/cierra la ficha del bicho
void openClock();  // prototipo
int16_t boxDexAt(uint16_t index);
uint8_t boxPageCount();
int sceneHour();
uint8_t currentDayPhase();
StrId dayPhaseTextId(uint8_t phase);
bool teamCardTap(int16_t x, int16_t y);
bool pokeboxCardTap(int16_t x, int16_t y);
void pokeboxCardReset();
void teamCardReset();
void showTeamMessage(StrId id);
bool mainScreenReadyForShake();
void maybeOfferMorning(uint32_t now);
uint32_t pmdActTotalMs(const PmdAct &a);
void startCleanGame();
void startTypeGame();
void cleanTap(int16_t x, int16_t y);
void typeTap(int16_t x, int16_t y);
void expeditionCardTap(int16_t x, int16_t y);
uint32_t expeditionNowEpoch();
bool expeditionHudVisible();
bool inExpeditionHudHit(int16_t x, int16_t y);
void openExpeditionCard();
void drawExpeditionHud();
bool inStepsHudHit(int16_t x, int16_t y);
void openStepsCard();
void drawStepsHud();

void onSwipeV(int dir) {
  if(exchangeGame.active() || party.active()) return;
  if (cardOpen && hats.active) {
    hats.active=false;
    cardDirty=true;
    lockTouchBrief();
    return;
  }
  if (helpOpen) { helpOpen = false; clockOpen = true; clockDirty = true; lockTouchBrief(); sfxPlay(SFX_TAP); return; }
  if (pet.awaitingStarter()) return;  // bloqueado durante la eleccion de inicial
  if (wildPromptUntil && deadlineActive(millis(), wildPromptUntil)) return;
  if (wildPromptUntil) wildPromptUntil = 0;
  if (gameMenuOpen) return;
  if (gameOpen || galleryOpen || kbOpen || sackOpen || battleOpen || pet.ceremony) return;
  if (clockOpen) { clockOpen = false; markUiDirty(); lockTouchBrief(); sfxPlay(SFX_TAP); return; }
  if (cardOpen) {
    if (pvpAppActive()) { pvpAppSwipeV(dir); return; }
    pvpCardResetSub();
    if (dir < 0) { cardOpen = false; expeditionTrainChoiceOpen = false; markUiDirty(); lockTouchBrief(); sfxPlay(SFX_TAP); }  // arriba cierra la ficha
    return;
  }
  if (dir > 0) {                    // deslizar abajo: ajustar hora
    if (!confirmUntil && !feedMenuUntil) openClock();
  } else if (!pet.isEgg() && !confirmUntil && !feedMenuUntil && !choiceKind) {
    cardOpen = true;                // deslizar arriba: ficha
    cardPage = 0;
    cardDirty = true;
    lockTouchBrief();
    sfxPlay(SFX_MENU);
  }
}

// deslizar: dir +1 = hacia la derecha
void closeGalleryDetail() {
  galleryDetail=0;
  galleryPmd.unload();
  galleryDirty=true;
  if(galleryFromBox) {
    galleryFromBox=galleryOpen=false;
    cardOpen=cardDirty=true;
    cardPage=3;
  }
  lockTouchBrief();
}

void onSwipe(int dir) {
  if(exchangeGame.active() || party.active()) return;
  if (cardOpen && hats.active) {
    hats.step(-dir);
    cardDirty=true;
    sfxPlay(SFX_TAP);
    return;
  }
  if (helpOpen) {
    if (dir < 0 && helpPage + 1 < HELP_PAGE_COUNT) { helpPage++; helpDirty = true; }
    else if (dir > 0 && helpPage > 0) { helpPage--; helpDirty = true; }
    sfxPlay(SFX_MENU);
    return;
  }
  if (pet.awaitingStarter()) {
    if (!kbOpen && starterEast) voyage.select(-dir);
    else if (!kbOpen && starterRegion==0xff) {
      if (dir<0 && starterPage+1<east::startPages) ++starterPage;
      if (dir>0 && starterPage) --starterPage;
      starterDirty=true;
    }
    return;
  }
  if (wildPromptUntil && deadlineActive(millis(), wildPromptUntil)) return;
  if (wildPromptUntil) wildPromptUntil = 0;
  if (feedMenuUntil) { berryPage=dir<0; feedMenuUntil=millis()+30000; lockTouchBrief(); return; }
  if (gameMenuOpen) {
    if (pendingGame<0) turnGameMenu(dir<0 ? 1 : 0);
    return;
  }
  if (gameOpen || kbOpen || clockOpen || battleOpen) return;
  if (cardOpen) {  // dentro de la ficha: cambiar paginas
    if (pvpAppActive()) { pvpAppSwipe(dir); return; }
    if (cardPage == ADV_PAGE && adventureStep(-dir)) { lockTouchBrief(); return; }
    int p = (int)cardPage + (dir > 0 ? -1 : 1);  // izquierda avanza
    uint8_t old = cardPage;
    cardPage = (uint8_t)((p + CARD_COUNT) % CARD_COUNT);  // wraps in both directions
    if (cardPage != old) { pvpCardResetSub(); teamCardReset(); advReset(); bagOpen=false; expeditionTrainChoiceOpen = false; cardDirty = true; sfxPlay(SFX_MENU); }
    return;
  }
  if (!galleryOpen) {
    if (!pet.ceremony && !confirmUntil) {
      galleryOpen = true;
      galleryPage = 0;
      galleryDetail = 0;
      galleryDirty = true;
      lockTouchBrief();
      sfxPlay(SFX_MENU);
    }
    return;
  }
  if (galleryDetail) { closeGalleryDetail(); return; }
  int np = galleryPage - dir;  // deslizar a la izquierda avanza pagina
  int maxPage = galleryIndex.pages() - 1;
  if (np < 0) {                // retroceder desde la primera = salir
    galleryOpen = false;
    galleryPmd.unload();
    markUiDirty();
    lockTouchBrief();
    sfxPlay(SFX_TAP);
    return;
  }
  if (np > maxPage) np = maxPage;
  if (np != galleryPage) {
    galleryPage = np;
    galleryDirty = true;
    sfxPlay(SFX_MENU);
  }
}

static constexpr pocket::Rect GAME_MENU_TILES[] = {
  {68,115,157,72},{241,115,157,72},{68,206,157,72},{241,206,157,72},{68,297,157,66},{241,297,157,66}
};

int8_t gameMenuHit(int16_t x, int16_t y) {
  if (gameMenuPage) {
    const int more = pages::hit(x,y,2,pages::moreGame);
    return more<0 ? -1 : CHESS_CHOICE+more;
  }
  for(int i=0;i<6;i++) if(GAME_MENU_TILES[i].hit(x,y)) return i;
  return -1;
}

void turnGameMenu(uint8_t page) {
  if (page == gameMenuPage) return;
  gameMenuPage = page;
  gameMenuDirty = true;
  lockTouchBrief();
  sfxPlay(SFX_MENU);
}

// ---------- chess (chess_game.h has the rules of the screen, chess_worker.h the engine task) ----------

void openChess() {
  if (pet.isEgg() || pet.sleeping || pet.ceremony) return;
  if (!chessGame) chessGame = new (std::nothrow) chessui::Game;
  if (!chessGame || !chessWorker.begin()) {
    closeChess();
    sfxPlay(SFX_DENY);
    return;
  }
  chessRadio = chessAtTable = false;
  chessGame->start(chessLevel, esp_random() | 1);
  showChess();
}

void showChess() {
  gameMenuOpen = false;
  gameOpen = true;
  gameMode = CHESS_MODE;
  gameOverUntil = 0;
  lockTouchBrief(220);
  sfxPlay(SFX_GAME_START);
}

// Both boards choose this, find each other and compare codes, as in a trade.
void openChessTable() {
  if (pet.isEgg() || pet.sleeping || pet.ceremony) return;
  if (!chessGame) chessGame = new (std::nothrow) chessui::Game;
  chessRadio = true;
  if (!chessGame || togetherBlocked() || !chessLink.begin(pet.speciesId, pet.trainer, esp_random() | 1, millis())) {
    closeChess();
    sfxPlay(SFX_DENY);
    return;
  }
  chessAtTable = true;
  chessGame->dirty = true;
  showChess();
}

void closeChess() {
  chessWorker.end();
  if (chessRadio) chessLink.leave(millis());
  chessRadio = chessAtTable = false;
  delete chessGame;
  chessGame = nullptr;
  gameOpen = false;
  gameMenuOpen = true;
  markUiDirty();
  lockTouchBrief(240);
}

void rewardChess() {
  const chess::Outcome outcome = chessGame->match.outcome();
  const uint8_t joyBefore = pet.joy;
  chessDefence = pet.applyChessResult(outcome == chess::Outcome::Win ? 1 : outcome == chess::Outcome::Draw ? 0 : -1,
                                      chessGame->match.level());
  chessJoy = pet.joy > joyBefore ? pet.joy - joyBefore : 0;
  lastInteract = millis();
  sfxPlay(outcome == chess::Outcome::Win ? SFX_MEDAL : outcome == chess::Outcome::Draw ? SFX_LEVEL : SFX_BATTLE_LOSS);
}

void chessEvent(chessui::Game::Event event) {
  using chessui::Game;
  switch (event) {
    case Game::Nothing: break;
    case Game::Tapped: case Game::Picked: sfxPlay(SFX_TAP); break;
    case Game::Moved: sfxPlay(SFX_MENU); break;
    case Game::Replied: sfxPlay(chessGame->match.check() ? SFX_DENY : SFX_MENU); break;
    case Game::Finished:
      renderChess();  // show the last move first, saving the reward can take a moment
      rewardChess();
      break;
    case Game::Again:
      if (chessRadio) { openChessTable(); break; }
      chessGame->start(chessLevel, esp_random() | 1);
      lockTouchBrief(220);
      sfxPlay(SFX_GAME_START);
      break;
    case Game::Leave:
      closeChess();
      sfxPlay(SFX_TAP);
      break;
  }
}

void chessTableTap(int16_t x, int16_t y) {
  if (balls::cancel.hit(x, y)) closeChess();
  else if (balls::accept.hit(x, y) && chessui::canAccept(chessLink)) chessLink.confirm();
  else return;
  if (chessGame) chessGame->dirty = true;
  swallowGesture = true;
  sfxPlay(SFX_TAP);
}

void chessRadioTick(uint32_t now) {
  if (!chessLink.active()) return;
  const bool playing = chessOpen() && chessRadio;
  if (!playing) {
    if (chessLink.state() != ChessLink::Leaving) chessLink.leave(now);  // the screen was closed by another path
    chessLink.tickGoodbye(now);
    return;
  }
  const auto event = chessLink.tick(now, chessGame->match);
  chessGame->setPartnerSilent(!chessAtTable && chessGame->match.phase() != chess::Phase::Finished && chessLink.partnerSilent(now));
  if (chessLink.state() < ChessLink::Play) lastInteract = now;  // finding each other takes a minute at most
  if (event == ChessLink::Nothing) return;
  lastInteract = now;  // light the screen again
  chessGame->dirty = true;
  switch (event) {
    case ChessLink::Started:
      chessAtTable = false;
      chessGame->startVersus(chessLink.color());
      lockTouchBrief(350);
      sfxPlay(SFX_GAME_START);
      break;
    case ChessLink::Moved: chessEvent(chessGame->opponentActed()); break;
    default:
      if (chessLink.state() > ChessLink::Leaving) {
        chessAtTable = true;
        sfxPlay(SFX_DENY);
      }
      lockTouchBrief(350);
      break;
  }
}

void chessTouch(bool pressed, int16_t x, int16_t y, uint32_t now) {
  const bool began = pressed && !wasPressed, ended = !pressed && wasPressed;
  wasPressed = pressed;
  if (began) {
    swallowGesture = dimStage > 0;  // the first touch only wakes the screen
    tX0 = tXl = x;
    tY0 = tYl = y;
    tStart = now;  // the hold that wakes a dark screen measures from here
    holdFired = false;
  }
  if (pressed || ended) lastInteract = now;
  if (swallowGesture) return;
  if (chessAtTable) {
    if (began) chessTableTap(x, y);
    return;
  }
  if (began) chessEvent(chessGame->press(x, y));
  else if (pressed) {
    tXl = x;
    tYl = y;
    chessGame->drag(x, y);
  } else if (ended) chessEvent(chessGame->release(tXl, tYl));
}

void chessTick(uint32_t now) {
  chessRadioTick(now);
  if (!chessOpen() || chessRadio) {
    if (chessOpen() && !wasPressed) chessGame->cancelTouch();
    return;
  }
  if (!wasPressed) chessGame->cancelTouch();  // the finger was dropped by a touch lock or the power button
  if (chessGame->thinking()) lastInteract = now;
  chessEvent(chessGame->tick(now, chessWorker));
}

int gameLevelRows(int8_t choice) {  // Endless comes fourth, where a game has it
  return choice==training::Run || choice==BOAT_CHOICE ? 4 : 3;
}

void openArcade(training::Mode mode) {
  if (pet.isEgg() || pet.sleeping || pet.ceremony) return;
  gameOpen=true; gameMenuOpen=false; gameMode=5+mode;
  gameOverUntil=0; gameGain=0; gameNewHi=false;
  arcade.prepare(mode,imuTiltX(),imuTiltY(),gameLevel);
  swallowGesture=false;
  lockTouchBrief(220);
}

void startGameMenuChoice(uint8_t idx) {
  switch (idx) {
    case 0: case 1: case 2:
      openArcade((training::Mode)idx);
      break;
    case BOAT_CHOICE: openArcade(training::Boat); break;
    case 3: startCleanGame(); break;
    case 4: startTypeGame(); break;
    case 5: gameMenuOpen = false; openAdventure(); sfxPlay(SFX_MENU); break;
    case CHESS_CHOICE: openChess(); break;
  }
}

void onTap(int16_t x, int16_t y) {
  if (party.active()) { partyTap(x, y); return; }
  if(exchangeGame.active()) {
    if(balls::accept.hit(x,y)) exchangeGame.confirm();
    else if(balls::cancel.hit(x,y)) {
      exchangeGame.close();
      teamCardReset();
    }
    lockTouchBrief();
    cardDirty=true;
    return;
  }
  // Serial.printf("TOUCH %d %d\n", x, y);  // diagnostico (silenciado: satura el log)
  if (kbOpen) {  // klawiatura (rowniez nick trenera przy starcie) ma pierwszenstwo
    keyboardTap(x, y);
    return;
  }
  if (pet.awaitingStarter()) {  // primera partida: region y despues inicial
    if (starterEast) {
      const int chosen=east::startTap(voyage,x,y);
      if (chosen==east::backToRegions) starterEast=false;
      else if (chosen>0 && pet.chooseEastStarter(chosen)) {
        starterEast=false;
        starterRegion=starterPreview=0xff;
        markUiDirty();
        sfxPlay(SFX_HATCH);
      }
      starterDirty=true;
      lockTouchBrief();
      return;
    }
    if (starterRegion == 0xFF) {
      if(pages::left.hit(x,y) || pages::right.hit(x,y)) {
        if(pages::left.hit(x,y) && starterPage) --starterPage;
        if(pages::right.hit(x,y) && starterPage+1<east::startPages) ++starterPage;
        starterDirty=true;
        lockTouchBrief();
        return;
      }
      for(int i=0;i<4;i++) {
        if (balls::regions[i].hit(x,y)) {
          starterPreview=0xff;
          const int choice=east::startRow(starterPage,i);
          if (choice==east::empty) return;
          if (choice==east::launch) { voyage={}; starterEast=true; }
          else starterRegion=choice;
          starterDirty = true;
          lockTouchBrief();
          sfxPlay(SFX_TAP);
          break;
        }
      }
      return;
    }
    int i=balls::pick(x,y,true);
    if (i>=0) {
      starterPreview=i;
      speciesChirpPlay(regions[starterRegion].starters[i]);
    } else if (balls::cancel.hit(x,y)) {
      starterRegion=starterPreview=0xff;
      sfxPlay(SFX_TAP);
    } else if (starterPreview<3 && balls::accept.hit(x,y)) {
      pet.chooseStarter(regions[starterRegion].starters[starterPreview]);
      starterRegion=starterPreview=0xff;
      markUiDirty();
      sfxPlay(SFX_TAP);
    } else return;
    starterDirty=true;
    lockTouchBrief();
    return;
  }
  if (galleryOpen) {
    galleryTap(x, y);
    return;
  }
  if (helpOpen) {
    helpTap(x, y);
    return;
  }
  if (clockOpen) {
    clockTap(x, y);
    return;
  }
  if (pet.ceremony) return;  // durante la despedida no hay botones
  if (cardOpen) {
    if (pvpAppActive()) { pvpAppTap(x, y); return; }
    if (hats.active) {
      auto result = hats.tap(x,y);
      if (result == wardrobe::Picker::Ignore) return;
      if (result == wardrobe::Picker::Save) { pet.setHat(hats.preview); pet.setCompanion(hats.extra); }
      cardDirty=true;
      sfxPlay(result == wardrobe::Picker::Save ? SFX_ITEM_USE : SFX_TAP);
      lockTouchBrief(140);
      return;
    }
    if (cardPage==7 && expeditionTrainChoiceOpen) { expeditionCardTap(x,y); return; }
    if (pages::left.hit(x,y) || pages::right.hit(x,y)) {
      onSwipe(x<CX?1:-1);
      lockTouchBrief();
      return;
    }
    if (pages::back.hit(x,y)) {
      if(cardPage==9 && pvpCardTap(x,400)) return;
      if(cardPage==7 && bagOpen) { bagOpen=false; cardDirty=true; }
      else if(cardPage==ADV_PAGE && adventureBack()) cardDirty=true;
      else { cardOpen=false; teamCardReset(); pvpCardResetSub(); markUiDirty(); }
      lockTouchBrief();
      sfxPlay(SFX_TAP);
      return;
    }
    if (cardPage == 0 && wardrobe::open.hit(x,y)) {
      if (!pet.isEgg()) {
        uint16_t open = 0;
        for (uint8_t i = 1; i < COMP_COUNT; i++) open |= (uint16_t)(adventure.companionUnlocked(i) << i);
        hats.begin(pet.hat, pet.companion(), open);
        cardDirty = true;
        sfxPlay(SFX_MENU);
        lockTouchBrief();
      }
    }
    else if (cardPage == 0 && inProfilePetPortrait(x, y)) {
      speciesChirpPlay(pet.speciesId, true);
    }
    else if (cardPage == 0 && !pet.isEgg() && !pet.ceremony && !pet.evolving() && balls::releaseActive.hit(x,y)) {
      if (pet.favorite) {  // strona druzyny ma serce i miejsce na wyjasnienie
        cardPage = 10;
        teamCardReset();
        showTeamMessage(S_FAV_LOCK);
        lockTouchBrief();
        sfxPlay(SFX_DENY);
        return;
      }
      cardOpen = false; teamCardReset(); pvpCardResetSub();  // the dialog is drawn on the home screen
      confirmUntil = millis() + RELEASE_DIALOG_MS;
      markUiDirty();
      lockTouchBrief();
      sfxPlay(SFX_MENU);
    }
    else if (cardPage == 0 && y < 84) openKeyboard(0);  // tocar el nombre = renombrar
    else if (cardPage == 0 && y >= 354 && y < 390) {
      uint8_t count = pet.unlockedCollectionFrameCount();
      uint8_t next = pet.collectionFrame;
      if (x >= 62 && x <= 146) next = pet.collectionFrame == 0 ? count - 1 : pet.collectionFrame - 1;
      else if (x >= 320 && x <= 404) next = (uint8_t)((pet.collectionFrame + 1) % count);
      else return;
      if (pet.setCollectionFrame(next)) {
        cardDirty = true;
        sfxPlay(SFX_MENU);
        lockTouchBrief();
      }
    }
    else if (cardPage == 3) {
      if (balls::sortBox.hit(x,y)) {
        boxSort = (boxSort + 1) % 3;
        boxPage = 0;
        cardDirty = true;
        sfxPlay(SFX_TAP);
      } else if (balls::prev.hit(x,y)) {
        if (boxPage > 0) { boxPage--; cardDirty = true; }
        sfxPlay(SFX_TAP);
      } else if (balls::next.hit(x,y)) {
        uint8_t pages = boxPageCount();
        if (boxPage + 1 < pages) { boxPage++; cardDirty = true; }
        sfxPlay(SFX_TAP);
      } else {
        int row = balls::boxIndex(x,y);
        if (row >= 0) {
          int16_t dex = boxDexAt((uint16_t)boxPage * 5 + row);
          if (dex > 0) {
            cardOpen = false;
            galleryFromBox = true;
            galleryOpen = true;
            galleryDetail = dex;
            galleryDirty = true;
            lockTouchBrief();
            galleryPmd.load(dex, pet.isShinyRegistered(dex));
            sfxPlay(SFX_TAP);
            speciesChirpPlay(dex);
          }
        } else if (y >= 400) {
          cardOpen = false;
          markUiDirty();
          lockTouchBrief();
        }
      }
    } else if (cardPage == 4 && y >= 286 && y <= 336 && x >= 82 && x <= 384) {
      cardOpen = false;
      markUiDirty();
      lockTouchBrief();
      startBattle();
    } else if (cardPage == 4 && y >= 330 && y <= 388 && x >= 82 && x <= 384) {
      cardOpen = false;            // boton ENTRENAR FUERZA
      markUiDirty();
      lockTouchBrief();
      startSack();
    } else if (cardPage == 7) {
      expeditionCardTap(x, y);
    } else if (cardPage == 9 && pvpCardTap(x, y)) {
      // handled by the PvP card page
    } else if (cardPage == 10 && teamCardTap(x, y)) {
      // handled by the team card page
    } else if (cardPage == 11 && pokeboxCardTap(x, y)) {
      // handled by the Pokebox card page
    } else if (cardPage == ADV_PAGE && y < 396) {
      adventureTap(x, y);
    } else if (y >= 400) {
      cardOpen = false;
      markUiDirty();
      lockTouchBrief();
      sfxPlay(SFX_TAP);
    }
    return;
  }
  if (gameOpen) {
    gameTap(x, y);
    return;
  }
  if (battleOpen) {
    battleTap(x, y);
    return;
  }
  if (!gameMenuOpen && !choiceKind && !confirmUntil && !feedMenuUntil && !wildPromptUntil &&
      petEventUntil && deadlineActive(millis(), petEventUntil) && inPetEventHit(x, y)) {
    acceptPetEvent();
    return;
  }
  if (gameMenuOpen) {
    if (pendingGame>=0) {
      const bool chessMenu=pendingGame==CHESS_CHOICE;
      int level=chessMenu ? chessui::menuHit(x,y) : training::levelHit(x,y,gameLevelRows(pendingGame));
      if (level<0 && !training::exitButton.hit(x,y)) return;
      uint8_t choice=pendingGame;
      pendingGame=-1;
      gameMenuDirty=true;
      lockTouchBrief(180);
      if (chessMenu && level==chessui::TWO_PLAYERS) openChessTable();
      else if (chessMenu && level>=0) {
        chessLevel=chessui::MENU_LEVELS[level];
        openChess();
      } else if (level>=0) {
        gameLevel=training::Difficulty(level);
        startGameMenuChoice(choice);
      } else sfxPlay(SFX_TAP);
      return;
    }
    if (gameMenuPage ? pages::left.hit(x,y) : pages::right.hit(x,y)) {
      turnGameMenu(!gameMenuPage);
      return;
    }
    int8_t hit = gameMenuHit(x, y);
    if (hit>=0 && hit!=5) {
      pendingGame=hit;
      gameMenuDirty=true;
      lockTouchBrief(180);
      sfxPlay(SFX_TAP);
      return;
    }
    if (hit >= 0) { lockTouchBrief(140); startGameMenuChoice((uint8_t)hit); }
    else { gameMenuOpen = false; markUiDirty(); lockTouchBrief(); sfxPlay(SFX_TAP); }
    return;
  }
  if (wildPromptUntil) {
    if (deadlineActive(millis(), wildPromptUntil)) {
      bool fight = (x >= 93 && x <= 373 && y >= 226 && y <= 270);
      bool later = (x >= 93 && x <= 373 && y >= 278 && y <= 322);
      if (fight) {
        startWildBattle(wildPromptDex, wildPromptLevel, wildPromptShiny ? 1 : 0);
      } else if (later) {
        wildPromptUntil = 0;
        scheduleNextWild(millis());
        sfxPlay(SFX_TAP);
      }
    } else {
      wildPromptUntil = 0;
    }
    return;
  }
  if (feedMenuUntil && !choiceKind && !confirmUntil) {
    if (deadlineReached(millis(),feedMenuUntil) || snacks::close.hit(x,y)) {
      feedMenuUntil=0; lockTouchBrief(); return;
    }
    if ((berryPage?snacks::prev:snacks::next).hit(x,y)) {
      berryPage=!berryPage; feedMenuUntil=millis()+30000;
      lockTouchBrief(); sfxPlay(SFX_TAP); return;
    }
    int item=pages::hit(x,y,4,snacks::tile);
    if(item<0)return;
    if(!berryPage)pet.feedSnack(item);
    else if(item==3)pet.feedCandy();
    else pet.feedBerry(item);
    feedMenuUntil=0; lockTouchBrief(320); sfxPlay(SFX_EAT);
    return;
  }
  if (!choiceKind && !confirmUntil && inExpeditionHudHit(x, y)) {
    openExpeditionCard();
    return;
  }
  if (!choiceKind && !confirmUntil && inStepsHudHit(x, y)) {
    openStepsCard();
    return;
  }
  if (choiceKind) {          // dialogo de decision o selector de objetivo evolutivo
    if (choiceKind == 3) {
      uint8_t options = pet.evolutionOptionCount();
      for (uint8_t i = 0; i < options; i++) {
        int y = 158 + i * 45;
        if (x >= 82 && x <= 394 && y <= 194 + i * 45 && y >= 158 + i * 45) {
          int16_t target = pet.evolutionOption(i);
          int16_t old = pet.speciesId;
          pet.evolveTo(target);
          evoPmd.load(old, pet.shiny);
          choiceKind = 0;
          return;
        }
      }
      if (y >= 392 && y <= 444) choiceKind = 0;
      return;
    }
    bool b1 = (x >= 93 && x <= 373 && y >= 206 && y <= 258);  // accion
    bool b2 = (x >= 93 && x <= 373 && y >= 268 && y <= 320);  // mantener / quedaros
    if (choiceKind == 1) {                 // evolucion
      if (b1) {
        if (pet.evolutionOptionCount() > 1) {
          choiceKind = 3;
          choiceUntil = millis() + 12000;
          return;
        }
        int16_t old = pet.speciesId;
        pet.evolveTo(pet.evolutionOption(0));
        evoPmd.load(old, pet.shiny);
      }
      else if (b2) pet.declineEvolve();
    } else if (choiceKind == 2) {          // despedida
      if (b1) pet.startFarewell();
      else if (b2) pet.declineFarewell();
    }
    choiceKind = 0;
    return;
  }
  if (confirmUntil) {        // dialogo "soltar?": SI / NO
    if (!releaseYes.hit(x, y)) confirmUntil = 0;  // TAK dziala tylko przez przytrzymanie
    return;
  }
  if (pet.isEgg()) {
    pet.eggTap();
    sfxPlay(SFX_TAP);
    return;
  }
  // boton de evolucion: abre el dialogo evolucionar/mantener
  if (pet.wantEvolveButton() && x >= EVO_BTN_X && x <= EVO_BTN_X + EVO_BTN_W &&
      y >= EVO_BTN_Y && y <= EVO_BTN_Y + EVO_BTN_H) {
    if (pet.canEvolveNow()) {
      choiceKind = 1; choiceUntil = millis() + 12000;
    } else {
      StrId blocked = pet.evolutionNeedsMoreBond() ? S_EVO_NEED_BOND : S_EVO_BLOCKED;
      snprintf(petEventMsg, sizeof(petEventMsg), "%s", T(blocked));
      petEventFeedbackUntil = millis() + 1800;
      sfxPlay(SFX_DENY);
    }
    return;
  }
  // botones de final (mismo recuadro): escapada directa; despedida abre dialogo
  if (x >= FAR_BTN_X && x <= FAR_BTN_X + FAR_BTN_W &&
      y >= FAR_BTN_Y && y <= FAR_BTN_Y + FAR_BTN_H) {
    if (pet.canRunawayNow()) { pet.startRunaway(); return; }
    if (pet.wantFarewellButton()) { choiceKind = 2; choiceUntil = millis() + 12000; return; }
  }
  for (int i = 0; i < pocket::HomeCount; ++i) {
    if (!pocket::home[i].hit(x,y)) continue;
    if (pet.sleeping && i <= pocket::Fight && i != pocket::Sleep) {
      sfxPlay(SFX_DENY);
      return;
    }
    lockTouchBrief(140);
    switch (i) {
      case pocket::Food: berryPage=false; feedMenuUntil = millis()+30000; lockTouchBrief(); break;
      case pocket::Play: gameMenuOpen = gameMenuDirty = true; gameMenuPage = 0; break;
      case pocket::Sleep: pet.toggleLight(); break;
      case pocket::Wash: startBath(); return;
      case pocket::Fight: startBattle(); return;
      default:
        teamCardReset();
        pvpCardResetSub();
        cardPage = pocket::homeCard(i);
        cardOpen = cardDirty = true;
        break;
    }
    sfxPlay(SFX_MENU);
    return;
  }
  // tocar al bicho = caricia
  if (inPetZone(x, y)) {
    Serial.println("PET");
    uint8_t r = pet.interactPet(currentDayPhase() == 2);
    // Der Spezies-Chirp ist direkte Rueckmeldung fuer jeden Pet-Tap. Er darf
    // nicht von der zehnminuetigen Pflege-Belohnung abhaengen.
    if (!pet.sleeping && audioMode() == SOUND_FULL) speciesChirpPlay(pet.speciesId, true);
    if (r == PET_INTERACT_NONE) return;
    StrId msg = S_WAIT;
    if (r & PET_INTERACT_BOND) msg = S_BOND_GAIN;
    else if (r & PET_INTERACT_JOY) msg = S_HAPPY_FB;
    snprintf(petEventMsg, sizeof(petEventMsg), "%s", T(msg));
    petEventFeedbackUntil = millis() + 1600;
    if (!pet.sleeping && audioMode() != SOUND_FULL)
      sfxPlay((r & PET_INTERACT_BOND) ? SFX_HEART : SFX_TAP);
  }
}

// ---------- render ----------

bool gNight = false;  // noche real (por hora) o durmiendo: lo fija render()
uint16_t inkColor() { return gNight ? UI_INK_NIGHT : UI_INK; }

// ---------- escena de fondo: bioma del tipo + hora real del RTC ----------

#define C565(r, g, b) ((uint16_t)((((r) >> 3) << 11) | (((g) >> 2) << 5) | ((b) >> 3)))
#define HORIZON 232  // linea donde el cielo se encuentra con el suelo

uint16_t lerp565(uint16_t a, uint16_t b, int i, int n) {
  if (n <= 0) return a;
  int ar = (a >> 11) & 31, ag = (a >> 5) & 63, ab = a & 31;
  int br = (b >> 11) & 31, bg = (b >> 5) & 63, bb = b & 31;
  return (uint16_t)((((ar + (br - ar) * i / n) << 11)) |
                    (((ag + (bg - ag) * i / n) << 5)) | (ab + (bb - ab) * i / n));
}

static uint8_t watermarkSlot() {
  return (uint8_t)((millis() / 20000UL) & 3U);
}

bool watermarkNeedsRedraw() {
  return !screenOff && watermarkDrawnSlot != (int8_t)watermarkSlot();
}

static uint16_t watermarkPixel(uint16_t base) {
  int r = ((base >> 11) & 31) * 255 / 31;
  int g = ((base >> 5) & 63) * 255 / 63;
  int b = (base & 31) * 255 / 31;
  int luminance = (r * 30 + g * 59 + b * 11) / 100;
  return lerp565(base, luminance > 145 ? 0x0000 : 0xFFFF, 1, 4);
}

static void drawWatermark(uint8_t slot) {
  static const uint8_t GLYPHS[3][7] = {
    { 0x0E, 0x11, 0x17, 0x15, 0x17, 0x10, 0x0E },  // @
    { 0x1F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E },  // S
    { 0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F },  // E
  };
  static const int16_t POS[4][2] = {
    { 74, 74 }, { 374, 74 }, { 74, 384 }, { 374, 384 },
  };
  uint16_t *fb = gfx->getFramebuffer();
  if (!fb) return;
  int16_t ox = POS[slot][0];
  int16_t oy = POS[slot][1];
  for (uint8_t glyph = 0; glyph < 3; glyph++) {
    for (uint8_t row = 0; row < 7; row++) {
      uint8_t bits = GLYPHS[glyph][row];
      for (uint8_t col = 0; col < 5; col++) {
        if (!(bits & (1U << (4 - col)))) continue;
        int16_t x = ox + glyph * 6 + col;
        int16_t y = oy + row;
        if (x < 0 || x >= LCD_WIDTH || y < 0 || y >= LCD_HEIGHT) continue;
        uint32_t idx = (uint32_t)y * LCD_WIDTH + x;
        fb[idx] = watermarkPixel(fb[idx]);
      }
    }
  }
}

// Nakladka zasilania: rysowana w flushStampedFrame, czyli na kazdym ekranie.
static const int POWER_CHIP_W = 92;
static const int POWER_CHIP_H = 16;
static const int POWER_CHIP_Y = 7;  // gorny brzeg okraglego wyswietlacza: szerokosc ograniczona
static const int POWER_ICON_W = 20;
static const int POWER_ICON_H = 10;
static const int POWER_LOW_PCT = 15;
static const int POWER_OK_PCT = 40;
static int32_t powerChipDrawnKey = -1;

static PowerState currentPowerState() {
  return powerStateOf(batPercent(), batCharging(), usbPresent());
}

static int32_t currentPowerChipKey() {
  return powerChipKey(batPercent(), currentPowerState());
}

bool powerChipNeedsRedraw() {
  return !screenOff && currentPowerChipKey() != powerChipDrawnKey;
}

bool overlayNeedsRedraw() {
  return watermarkNeedsRedraw() || powerChipNeedsRedraw();
}

static void drawPowerChip() {
  powerChipDrawnKey = currentPowerChipKey();
  PowerState state = currentPowerState();
  if (state == POWER_NO_BATTERY) return;
  int pc = constrain(batPercent(), 0, 100);
  uint16_t col = state != POWER_BATTERY ? UI_BAR_OK
                 : (pc >= POWER_OK_PCT) ? UI_INK
                 : (pc >= POWER_LOW_PCT) ? UI_BAR_WARN
                                         : UI_BAR_BAD;
  StrId labelId = state == POWER_CHARGING ? S_PWR_CHG
                  : state == POWER_USB ? S_PWR_USB
                                       : S_PWR_BAT;
  int x = CX - POWER_CHIP_W / 2, y = POWER_CHIP_Y;
  gfx->fillRoundRect(x, y, POWER_CHIP_W, POWER_CHIP_H, 8, UI_WHITE);
  gfx->drawRoundRect(x, y, POWER_CHIP_W, POWER_CHIP_H, 8, col);
  int ix = x + 6, iy = y + (POWER_CHIP_H - POWER_ICON_H) / 2;
  gfx->drawRoundRect(ix, iy, POWER_ICON_W, POWER_ICON_H, 2, UI_INK);
  gfx->fillRect(ix + POWER_ICON_W, iy + 3, 2, POWER_ICON_H - 6, UI_INK);  // borne
  int fw = (POWER_ICON_W - 4) * pc / 100;
  if (fw > 0) gfx->fillRect(ix + 2, iy + 2, fw, POWER_ICON_H - 4, col);
  char label[16];
  snprintf(label, sizeof(label), "%d%% %s", pc, T(labelId));
  pen.setTextColor(UI_INK);
  pen.setTextSize(1);
  pen.setCursor(ix + POWER_ICON_W + 8, y + 4);
  pen.print(label);
}

void flushStampedFrame() {
  uint8_t slot = watermarkSlot();
  drawWatermark(slot);
  watermarkDrawnSlot = (int8_t)slot;
  drawPowerChip();
  gfx->flush();
}

int sceneHour() {
  return sceneHourFromEpoch(pet.lastSeenEpoch);
}

uint8_t currentDayPhase() {
  return dayPhaseFromHour(sceneHour());
}

StrId dayPhaseTextId(uint8_t phase) {
  switch (phase) {
    case 0: return S_MORNING;
    case 2: return S_EVENING;
    case 3: return S_NIGHT;
    default: return S_DAY;
  }
}

// suelo de cada bioma de dia (de noche se mezcla hacia el azul nocturno)
static const uint16_t BIOME_SOIL[6] = {
  C565(0x7e, 0xc0, 0x7f),  // 0 pradera
  C565(0xdc, 0xca, 0x94),  // 1 playa (arena)
  C565(0x4f, 0x8a, 0x55),  // 2 bosque
  C565(0x8a, 0x55, 0x44),  // 3 volcan
  C565(0xa8, 0x90, 0x6a),  // 4 montana
  C565(0xe6, 0xee, 0xf5),  // 5 nieve
};

void drawClouds(uint32_t now, uint16_t col) {
  for (int k = 0; k < 2; k++) {
    int cx = (int)((now / 50 + k * 250) % 560) - 40;
    int cy = 70 + k * 34;
    gfx->fillCircle(cx, cy, 16, col);
    gfx->fillCircle(cx + 18, cy + 3, 13, col);
    gfx->fillCircle(cx - 15, cy + 4, 12, col);
  }
}

void drawScene(uint8_t biome, uint32_t now, bool night) {
  int h = sceneHour();
  uint16_t top, bot;
  if (night)            { top = C565(0x0c, 0x12, 0x24); bot = C565(0x1e, 0x26, 0x46); }
  else if (h < 8)       { top = C565(0xd1, 0x6a, 0x86); bot = C565(0xf3, 0xb8, 0x7c); }  // amanecer
  else if (h < 18)      { top = C565(0x8f, 0xc8, 0xea); bot = C565(0xdc, 0xee, 0xe6); }  // dia
  else                  { top = C565(0xc7, 0x5a, 0x4a); bot = C565(0xf0, 0xae, 0x64); }  // atardecer

  // cielo en bandas
  for (int y = 0; y < HORIZON; y += 8)
    gfx->fillRect(0, y, 466, 8, lerp565(top, bot, y, HORIZON));

  // sol o luna
  if (night) {
    gfx->fillCircle(360, 78, 24, C565(0xe8, 0xee, 0xf5));
    gfx->fillCircle(370, 72, 22, lerp565(top, bot, 78, HORIZON));  // creciente
    for (auto &st : STARS) gfx->fillRect(st[0], st[1], 4, 4, UI_WHITE);
  } else if (h < 18) {
    gfx->fillCircle(360, 84, 26, h < 8 ? C565(0xff, 0xd9, 0x8a) : C565(0xff, 0xe7, 0x9f));
    drawClouds(now, C565(0xff, 0xff, 0xff));
  } else {
    gfx->fillCircle(233, HORIZON - 6, 34, C565(0xff, 0xf1, 0xc8));  // sol poniente
  }

  // mar de la playa: una franja de agua sobre la arena
  uint16_t soil = BIOME_SOIL[biome < 6 ? biome : 0];
  if (night) soil = lerp565(soil, C565(0x16, 0x1c, 0x30), 9, 16);
  if (biome == 1) {
    uint16_t sea = night ? C565(0x1c, 0x34, 0x52) : C565(0x4f, 0x96, 0xc4);
    gfx->fillRect(0, HORIZON - 26, 466, 26, sea);
    for (int i = 0; i < 3; i++) {
      int wy = HORIZON - 22 + i * 7;
      uint16_t fc = night ? C565(0x3a, 0x58, 0x78) : C565(0xbf, 0xe6, 0xf5);
      gfx->fillRect(60 + ((now / 60 + i * 30) % 60), wy, 26, 2, fc);
      gfx->fillRect(300 - ((now / 60 + i * 20) % 60), wy, 26, 2, fc);
    }
  }

  // suelo
  gfx->fillRect(0, HORIZON, 466, 466 - HORIZON, soil);
  uint16_t hill = lerp565(soil, night ? C565(0x0c, 0x12, 0x24) : C565(0xff, 0xff, 0xff), 3, 16);
  gfx->fillRoundRect(-60, HORIZON - 14, 586, 60, 30, hill);

  // detalles del bioma
  uint16_t dk = lerp565(soil, C565(0x10, 0x18, 0x20), night ? 11 : 7, 16);
  if (biome == 2) {  // bosque: coniferas en silueta
    for (int tx : { 60, 150, 360, 416 }) {
      gfx->fillTriangle(tx, HORIZON - 46, tx - 16, HORIZON, tx + 16, HORIZON, dk);
      gfx->fillTriangle(tx, HORIZON - 60, tx - 12, HORIZON - 28, tx + 12, HORIZON - 28, dk);
    }
  } else if (biome == 3) {  // volcan: rocas y brasas
    gfx->fillTriangle(70, HORIZON, 40, HORIZON + 30, 100, HORIZON + 30, dk);
    gfx->fillTriangle(400, HORIZON + 4, 372, HORIZON + 30, 430, HORIZON + 30, dk);
    if (!night)
      for (int e = 0; e < 4; e++)
        gfx->fillRect(120 + e * 70, HORIZON + 8 + (e % 2) * 6, 4, 4, C565(0xff, 0x9b, 0x3a));
  } else if (biome == 4) {  // montana: cumbres al fondo
    gfx->fillTriangle(140, HORIZON - 50, 60, HORIZON, 220, HORIZON, dk);
    gfx->fillTriangle(330, HORIZON - 38, 250, HORIZON, 410, HORIZON, dk);
  } else if (biome == 5 && !night) {  // nieve: copos cayendo
    for (int f = 0; f < 10; f++) {
      int fx = (f * 53 + now / 40) % 466;
      int fy = (f * 90 + now / 18) % HORIZON;
      gfx->fillRect(fx, fy, 3, 3, UI_WHITE);
    }
  } else if (biome == 0) {  // pradera: matas de hierba
    for (int gx : { 80, 175, 300, 395 })
      for (int b = -1; b <= 1; b++)
        gfx->fillRect(gx + b * 5, HORIZON + 6, 2, 8 + (b == 0 ? 4 : 0), dk);
  }
}

// primera partida: elige inicial entre Bulbasaur / Charmander / Squirtle
void renderStarterRegionSelect() {
  if (!starterDirty) { perfRenderSkipCount++; return; }
  starterDirty = false;
  pocket::View v{gfx->getFramebuffer()};
  v.scene(false);
  v.panel({98,44,270,43},18,pocket::ink);
  v.label(CX,65,252,22,gLang==LANG_PL?"Wybierz krainę":T(S_CHOOSE_REGION));
  for(int i=0;i<4;i++) {
    const int choice=east::startRow(starterPage,i);
    if (choice==east::empty) break;
    if (choice==east::launch) { east::launchTile(v,i); continue; }
    const auto &region=regions[choice];
    auto r=balls::regions[i];
    v.panel(r,18,pocket::cream);
    v.label(156,r.cy(),138,21,region.name,pocket::ink);
    for (int j=0;j<3;j++)
      balls::portrait(v,thumbs.get(region.starters[j]),249+j*53,r.cy(),41);
  }
  if(starterPage) v.button(pages::left,"<",pocket::ice);
  if(starterPage+1<east::startPages) v.button(pages::right,">",pocket::ice);
  char page[12];
  snprintf(page,sizeof page,"%d / %d",starterPage+1,east::startPages);
  v.label(CX,417,106,18,page);
  flushStampedFrame();
}

void renderStarterSelect() {
  if (!starterDirty) { perfRenderSkipCount++; return; }
  starterDirty=false;
  pocket::View v{gfx->getFramebuffer()};
  const auto *ids=regions[starterRegion].starters;
  bool pl=gLang==LANG_PL;
  if (starterPreview<3) {
    int id=ids[starterPreview];
    balls::stage(v,regions[starterRegion].name,dexName(id),thumbs.get(id));
    v.button(balls::accept,pl?"Wybieram":T(S_OK),pocket::mint);
  } else {
    v.scene(false);
    v.panel({80,68,306,50},19,pocket::ink);
    v.label(CX,93,285,22,pl?"Wybierz przyjaciela":T(S_CHOOSE_STARTER));
    balls::ball(v,CX,168,38,0xf228,true);
  }
  for(int i=0;i<3;i++) balls::slot(v,i,true,i==starterPreview,true,thumbs.get(ids[i]));
  v.label(CX,324,355,17,pl?"Dotknij kulki, żeby zobaczyć":T(S_CHOOSE_STARTER));
  v.button(balls::cancel,pl?"Krainy":T(S_BACK),pocket::ice);
  flushStampedFrame();
}

void render() {
  if (overlayNeedsRedraw()) {
    starterDirty = true;
    cardDirty = true;
    clockDirty = true;
    helpDirty = true;
    keyboardDirty = true;
    gameMenuDirty = true;
    battleDirty = true;
    galleryDirty = true;
  }
  if (staticScreenClean()) { perfRenderSkipCount++; return; }
  if (kbOpen) {
    renderKeyboard();
    return;
  }
  if (pet.awaitingStarter()) {  // primera partida: region y starter (prioridad total)
    if (starterEast) {
      pocket::View v{gfx->getFramebuffer()};
      east::draw(v,voyage,millis(),true);
      pages::nav(v,voyage.mode==east::Pick,voyage.mode==east::Pick);
      flushStampedFrame();
    } else if (starterRegion == 0xFF) renderStarterRegionSelect();
    else renderStarterSelect();
    return;
  }
  if (galleryOpen) {
    renderGallery();
    return;
  }
  if (feedMenuUntil) {
    if (deadlineReached(millis(),feedMenuUntil) || pet.sleeping || pet.isEgg() || pet.ceremony || choiceKind || confirmUntil) feedMenuUntil=0;
    else {
      pocket::View v{gfx->getFramebuffer()};
      snacks::draw(v,berryPage,pet.berryKnown,pet.speciesId%3,[](int i,int x,int y){
        drawMap(i==0?SPR_ICON_FOOD:i==1?SPR_ICON_BERRY_B:i==2?SPR_ICON_BERRY_G:SPR_ICON_CANDY,16,x-24,y-24,3,false);
      });
      flushStampedFrame();
      return;
    }
  }
  if (gameOpen) {
    renderGame();
    return;
  }
  if (sackOpen) {
    renderSack();
    return;
  }
  if (battleOpen) {
    renderBattle();
    return;
  }
  if (helpOpen) {
    renderHelp();
    return;
  }
  if (clockOpen) {
    renderClock();
    return;
  }
  if (cardOpen) {
    renderCard();
    return;
  }
  if(gameMenuOpen) { drawGameMenu(); flushStampedFrame(); return; }
  int h = sceneHour();
  gNight = isVisualNight(h, pet.sleeping);
  if (pet.isEgg() || pet.ceremony)
    drawScene(pet.isEgg() ? 0 : DEX_TBL[pet.speciesId].biome, millis(), gNight);
  else pocket::View{gfx->getFramebuffer()}.scene(false,gNight);

  if (pet.ceremony) {
    const DexEntry &d = DEX_TBL[pet.speciesId];
    const char *msg = (pet.ceremony == CER_FAREWELL) ? T(S_FAREWELL)
                      : (pet.ceremony == CER_RUNAWAY) ? T(S_RUNAWAY)
                                                      : T(S_GOODBYE);
    drawHeader(dexName(pet.speciesId), d.accent, msg);
    drawCeremony();
    flushStampedFrame();
    return;
  }

  if (pet.isEgg()) {
    drawHeader(T(S_EGG_HDR), inkColor(), eggMsg());
    int s = 5, x = CX - 16 * s, y = PET_CY - 16 * s;
    if (deadlineActive(millis(), eggWiggleUntil))
      x += ((millis() / 40) % 2) ? 6 : -6;
    drawMap(SPR_EGG, SPRITE_H, x, y, s, false);
    if (pet.eggCracks() >= 1)
      for (auto &c : CRACK1) gfx->fillRect(x + c[0] * s, y + c[1] * s, s, s, INK_K);
    if (pet.eggCracks() >= 2)
      for (auto &c : CRACK2) gfx->fillRect(x + c[0] * s, y + c[1] * s, s, s, INK_K);
    gfx->fillRect(0, 312, 466, 154, gNight ? UI_BG_NIGHT : pocket::cream);
    if (pet.eggRarity() >= R_RARO) {
      const char *rar = (pet.eggRarity() == R_LEGENDARIO) ? T(S_EGG_LEGEND) : T(S_EGG_RARE);
      pen.setTextColor(pet.eggRarity() == R_LEGENDARIO ? UI_BAR_WARN : 0x4C98);
      pen.setTextSize(2);
      pen.setCursor(CX - strlen(rar) * 6, 316);
      pen.print(rar);
    }
    char reg[24];
    snprintf(reg, sizeof(reg), T(S_POKEDEX_FMT), pet.registeredCount(), DEX_COUNT);
    pen.setTextColor(inkColor());
    pen.setTextSize(2);
    pen.setCursor(CX - strlen(reg) * 6, 348);
    pen.print(reg);
    drawStepsHud();
  } else {
    pocket::View view{gfx->getFramebuffer()};
    char name[32];
    snprintf(name,sizeof name,"%s%s",pet.shiny?"*":"",pet.nick[0]?pet.nick:dexName(pet.speciesId));
    const int values[] = {pet.fullness,pet.joy,pet.energy,pet.hygiene};
    view.oval(CX,243,79,14,0x552c);
    drawPet();
    drawBath();
    view.homeControls(name,pet.level(),values,pet.sleeping);
    drawStepsHud();
    drawExpeditionHud();
    drawPoops();
    if (!expeditionHudVisible() && (pet.sleeping || pet.eating() || pet.fullness<25 || pet.energy<25 || pet.joy<25 || pet.hygiene<25)) {
      view.panel({162,76,142,24},10,pocket::ink);
      view.label(CX,88,134,14,pet.sleeping?"Zzz":statusMsg());
    }
    drawCelebration();
    drawPetEvent();

    if (pet.wantEvolveButton()) drawEvolveButton();        // CTA rojo: evolucionar
    else if (pet.canRunawayNow()) drawRunawayButton();     // CTA sombrio: escapada (abandono)
    else if (pet.wantFarewellButton()) drawFarewellButton();  // CTA dorado: despedida
  }

  if (morningUntil) {
    if (deadlineReached(millis(), morningUntil)) morningUntil = 0;
    else {
      const char *hello = T(S_GOOD_MORNING);
      gfx->fillRoundRect(90, 78, 286, 44, 14, UI_WHITE);
      gfx->drawRoundRect(90, 78, 286, 44, 14, inkColor());
      pen.setTextColor(inkColor());
      pen.setTextSize(2);
      pen.setCursor(CX - strlen(hello) * 6, 92);
      pen.print(hello);
    }
  }

  if (wildPromptUntil) {
    if (deadlineReached(millis(), wildPromptUntil)) wildPromptUntil = 0;
    else drawWildPrompt();
  }

  // dialogo "soltar?" (pulsacion larga sobre el bicho)
  if (confirmUntil) {
    if (deadlineReached(millis(), confirmUntil)) {
      confirmUntil = 0;
    } else {
      pocket::View v{gfx->getFramebuffer()};
      v.panel({63,149,340,178},23,pocket::ink);
      char q[56];
      snprintf(q,sizeof q,gLang==LANG_PL?"Wypuścić %s?":T(S_RELEASE_FMT),pet.nick[0]?pet.nick:dexName(pet.speciesId));
      v.label(CX,184,307,21,q);
      if(gLang==LANG_PL) v.label(CX,218,292,17,"Nie wróci do drużyny.",pocket::gold);
      balls::holdButton(v,releaseYes,T(S_HOLD),releaseHold.percent(millis()));
      v.button(releaseNo,T(S_NO),pocket::mint);
    }
  }

  // dialogo de decision (evolucionar/mantener, despedirse/quedaros)
  if (choiceKind) {
    if (deadlineReached(millis(), choiceUntil)) choiceKind = 0;
    else drawChoiceDialog();
  }

  flushStampedFrame();
}

// ---------- minijuego: toques con la pokeball ----------

void drawGameMenu() {
  gameMenuDirty=false;
  pocket::View v{gfx->getFramebuffer()};
  const char *names[]={W(W_RUN_GAME),W(W_RAIN_GAME),W(W_GUARD_GAME),T(S_GAME_CLEAN),T(S_GAME_TYPE),W(W_ADVENTURE)};
  if(pendingGame==CHESS_CHOICE){chessui::drawMenu(v);return;}
  if(pendingGame>=0){training::picker(v,pendingGame==BOAT_CHOICE?W(W_BOAT_GAME):names[pendingGame],true,gameLevelRows(pendingGame));return;}
  if(gameMenuPage){
    pages::moreGames(v,W(W_CHESS),W(W_BOAT_GAME));
    chessui::drawPiece(v,chess::piece(chess::White,chess::Knight),125,pages::moreGame(0).cy(),2*chessui::PIECE_SIZE-8);
    training::boat::hull(v,125,pages::moreGame(1).cy()+2);
    return;
  }
  pages::games(v,names,GAME_MENU_TILES);
}

void startGame() {
  if (pet.isEgg() || pet.sleeping || pet.ceremony) return;
  gameMenuOpen = false;
  gameOpen = true;
  gameMode = 0;
  gameOverUntil = 0;
  gameScore = 0;
  gameMisses = 0;
  gameNewHi = false;
  gameGain = 0;
  hitTime = 0;
  ballLastHitAt = 0;
  gamePetX = 233;
  respawnBall();
  sfxPlay(SFX_GAME_START);
}

void spawnCatchTarget() {
  catchX = 86 + random(294);
  catchY = 118 + random(206);
  catchIcon = random(3);
  uint32_t life = 980;
  uint32_t speedup = (uint32_t)gameScore * 35;
  if (speedup > 530) speedup = 530;
  life -= speedup;
  catchTargetUntil = millis() + life;
}

void startCatchGame() {
  if (pet.isEgg() || pet.sleeping || pet.ceremony) return;
  gameMenuOpen = false;
  gameOpen = true;
  gameMode = 1;
  gameOverUntil = 0;
  gameScore = 0;
  gameMisses = 0;
  gameNewHi = false;
  gameGain = 0;
  catchUntil = millis() + 20000;
  spawnCatchTarget();
  sfxPlay(SFX_GAME_START);
}

void startMemoRound() {
  if (memoLen < 14) memoSeq[memoLen++] = random(4);
  memoShow = 0;
  memoInput = 0;
  memoActivePad = -1;
  memoHintPad = -1;
  memoShowing = true;
  memoNextAt = millis() + 350;
  memoTurnUntil = 0;
}

void startMemoGame() {
  if (pet.isEgg() || pet.sleeping || pet.ceremony) return;
  gameMenuOpen = false;
  gameOpen = true;
  gameMode = 2;
  gameOverUntil = 0;
  gameScore = 0;
  gameNewHi = false;
  gameGain = 0;
  memoLen = 0;
  memoRounds = 0;
  memoFlashPad = -1;
  memoHintPad = -1;
  memoFlashUntil = memoFailUntil = memoTurnUntil = 0;
  startMemoRound();
  sfxPlay(SFX_GAME_START);
}

void spawnCleanSpot() {
  for (uint8_t i = 0; i < 4; i++) {
    if (cleanAlive[i]) continue;
    cleanX[i] = 88 + random(290);
    cleanY[i] = 122 + random(224);
    cleanAlive[i] = true;
    cleanActive++;
    return;
  }
}

void startCleanGame() {
  if (pet.isEgg() || pet.sleeping || pet.ceremony) return;
  gameMenuOpen = false;
  gameOpen = true;
  gameMode = 3;
  gameOverUntil = 0;
  gameScore = 0;
  gameMisses = 0;
  gameNewHi = false;
  gameGain = 0;
  cleanActive = 0;
  for (uint8_t i = 0; i < 4; i++) cleanAlive[i] = false;
  cleanUntil = millis() + 18000;
  cleanSpawnAt = millis();
  spawnCleanSpot();
  sfxPlay(SFX_GAME_START);
}

static const uint8_t TYPE_DEF_POOL[] = {
  TYPE_GRASS, TYPE_FIRE, TYPE_WATER, TYPE_ELECTRIC, TYPE_ROCK, TYPE_GROUND,
  TYPE_FLYING, TYPE_POISON, TYPE_PSYCHIC, TYPE_GHOST, TYPE_DRAGON, TYPE_ICE
};
static const uint8_t TYPE_COUNTER_POOL[] = {
  TYPE_FIRE, TYPE_WATER, TYPE_GRASS, TYPE_GROUND, TYPE_WATER, TYPE_WATER,
  TYPE_ELECTRIC, TYPE_PSYCHIC, TYPE_BUG, TYPE_GHOST, TYPE_ICE, TYPE_FIRE
};
static const uint8_t TYPE_OPTION_POOL[] = {
  TYPE_NORMAL, TYPE_FIRE, TYPE_WATER, TYPE_ELECTRIC, TYPE_GRASS, TYPE_ICE,
  TYPE_FIGHTING, TYPE_POISON, TYPE_GROUND, TYPE_FLYING, TYPE_PSYCHIC, TYPE_BUG,
  TYPE_ROCK, TYPE_GHOST, TYPE_DRAGON
};

void nextTypeQuestion() {
  uint8_t q = (uint8_t)random(sizeof(TYPE_DEF_POOL));
  typeEnemy = TYPE_DEF_POOL[q];
  uint8_t correct = TYPE_COUNTER_POOL[q];
  typeCorrect = (uint8_t)random(3);
  for (uint8_t i = 0; i < 3; i++) typeChoice[i] = TYPE_NONE;
  typeChoice[typeCorrect] = correct;
  for (uint8_t i = 0; i < 3; i++) {
    if (i == typeCorrect) continue;
    uint8_t cand;
    do {
      cand = TYPE_OPTION_POOL[random(sizeof(TYPE_OPTION_POOL))];
    } while (cand == correct || cand == typeChoice[0] || cand == typeChoice[1] || cand == typeChoice[2] ||
             battleTypeEffectPct(cand, typeEnemy, TYPE_NONE) > 100);
    typeChoice[i] = cand;
  }
  typeUntil = millis() + training::delayMs(4200,gameLevel);
}

void startTypeGame() {
  if (pet.isEgg() || pet.sleeping || pet.ceremony) return;
  gameMenuOpen = false;
  gameOpen = true;
  gameMode = 4;
  gameOverUntil = 0;
  gameScore = 0;
  gameMisses = 0;
  gameNewHi = false;
  gameGain = 0;
  nextTypeQuestion();
  sfxPlay(SFX_GAME_START);
}

void respawnBall() {
  ballX = 112 + random(242);
  ballY = 82;
  float sp = 3.35f + gameScore * 0.14f;
  if (sp > 8.4f) sp = 8.4f;
  ballVX = random(2) ? sp : -sp;
  ballVX += ((int)random(9) - 4) * 0.28f;
  ballVY = 2.05f;
}

int ballHitRadius() {
  if (gameScore >= 20) return 38;
  if (gameScore >= 8) return 44;
  return 50;
}

void gameTap(int16_t x, int16_t y) {
  if (gameMode == 1) {
    catchTap(x, y);
    return;
  }
  if (gameMode == 2) {
    memoTap(x, y);
    return;
  }
  if (gameMode == 3) {
    cleanTap(x, y);
    return;
  }
  if (gameMode == 4) {
    typeTap(x, y);
    return;
  }
  if (gameOverUntil) return;
  if (y < 72) {  // tocar la cabecera = abandonar sin premio
    gameOpen = false;
    sfxPlay(SFX_TAP);
    return;
  }
  float dx = ballX - x, dy = ballY - y;
  int hitRadius = ballHitRadius();
  if (dx * dx + dy * dy < hitRadius * hitRadius) {  // toque a la bola!
    uint32_t now = millis();
    if (now - ballLastHitAt < 260 || ballVY < -0.25f) return;
    gameScore++;
    sfxPlay(SFX_MINIGAME_OK);
    float lift = 4.65f + (gameScore > 16 ? 1.7f : gameScore * 0.11f);
    ballVY = -lift;
    float drift = 0.38f + (gameScore >= 6 ? 0.08f : 0.0f) + (gameScore >= 14 ? 0.10f : 0.0f);
    float chaos = ((int)random(17) - 8) * 0.26f;
    ballVX += dx * drift + chaos;
    if (random(100) < 28) ballVX = -ballVX * (0.72f + random(45) * 0.01f);
    if (ballVX > 11.5f) ballVX = 11.5f;
    if (ballVX < -11.5f) ballVX = -11.5f;
    hitX = ballX;
    hitY = ballY;
    hitTime = now;
    ballLastHitAt = now;
  }
}

void finishCatchGame() {
  gameNewHi = (gameScore > pet.catchHi);
  gameGain = pet.applyCatchResult(gameScore);
  sfxPlay(gameNewHi && gameScore > 0 ? SFX_MEDAL : SFX_LEVEL);
  gameOverUntil = millis() + 4000;
}

void catchTap(int16_t x, int16_t y) {
  if (gameOverUntil) return;
  if (y < 72) { gameOpen = false; sfxPlay(SFX_TAP); return; }
  int dx = x - catchX, dy = y - catchY;
  if (dx * dx + dy * dy <= 52 * 52) {
    gameScore++;
    hitX = catchX;
    hitY = catchY;
    hitTime = millis();
    sfxPlay(SFX_MINIGAME_OK);
    spawnCatchTarget();
  } else if (++gameMisses >= 3) {
    finishCatchGame();
  } else {
    sfxPlay(SFX_MINIGAME_BAD);
  }
}

void finishMemoGame() {
  gameScore = memoRounds;
  gameNewHi = (memoRounds > pet.memoHi);
  gameGain = pet.applyMemoResult(memoRounds);
  sfxPlay(gameNewHi && memoRounds > 0 ? SFX_MEDAL : SFX_LEVEL);
  gameOverUntil = millis() + 4000;
}

int memoPadAt(int16_t x, int16_t y) {
  const int16_t px[4] = { 142, 324, 142, 324 };
  const int16_t py[4] = { 164, 164, 318, 318 };
  for (int i = 0; i < 4; i++) {
    int dx = x - px[i], dy = y - py[i];
    if (dx * dx + dy * dy <= 54 * 54) return i;
  }
  return -1;
}

void memoPadSound(uint8_t pad) {
  if (pad < 4) sfxPlay((uint8_t)(SFX_MEMO_PAD_0 + pad));
}

void memoTap(int16_t x, int16_t y) {
  if (gameOverUntil) return;
  if (y < 72) { gameOpen = false; sfxPlay(SFX_TAP); return; }
  if (memoShowing || memoFailUntil || deadlineActive(millis(), memoTurnUntil)) return;
  int pad = memoPadAt(x, y);
  if (pad < 0) return;
  if (pad != memoSeq[memoInput]) {
    memoFlashPad = pad;
    memoFlashGood = false;
    memoFlashUntil = millis() + 620;
    memoHintPad = memoSeq[memoInput];
    memoFailUntil = memoFlashUntil;
    sfxPlay(SFX_MINIGAME_BAD);
    return;
  }
  memoFlashPad = pad;
  memoFlashGood = true;
  memoFlashUntil = millis() + 180;
  memoPadSound((uint8_t)pad);
  memoInput++;
  if (memoInput >= memoLen) {
    memoRounds++;
    if (memoLen >= 14) finishMemoGame();
    else startMemoRound();
  }
}

void finishCleanGame() {
  gameNewHi = (gameScore > pet.cleanHi);
  gameGain = pet.applyCleanResult(gameScore);
  sfxPlay(gameNewHi && gameScore > 0 ? SFX_MEDAL : SFX_LEVEL);
  gameOverUntil = millis() + 4000;
}

void cleanTap(int16_t x, int16_t y) {
  if (gameOverUntil) return;
  if (y < 72) { gameOpen = false; sfxPlay(SFX_TAP); return; }
  for (uint8_t i = 0; i < 4; i++) {
    if (!cleanAlive[i]) continue;
    int dx = x - cleanX[i], dy = y - cleanY[i];
    int radius=training::cleanRadius(gameLevel);
    if (dx * dx + dy * dy <= radius * radius) {
      cleanAlive[i] = false;
      if (cleanActive) cleanActive--;
      gameScore++;
      hitX = cleanX[i];
      hitY = cleanY[i];
      hitTime = millis();
      sfxPlay(SFX_MINIGAME_OK);
      return;
    }
  }
  if (++gameMisses >= training::startingLives) finishCleanGame();
  else sfxPlay(SFX_MINIGAME_BAD);
}

void finishTypeGame() {
  gameNewHi = (gameScore > pet.typeHi);
  gameGain = pet.applyTypeResult(gameScore);
  sfxPlay(gameNewHi && gameScore > 0 ? SFX_MEDAL : SFX_LEVEL);
  gameOverUntil = millis() + 4000;
}

void typeTap(int16_t x, int16_t y) {
  if (gameOverUntil) return;
  if (y < 72) { gameOpen = false; sfxPlay(SFX_TAP); return; }
  int idx = -1;
  for (int i = 0; i < 3; i++) {
    int by = 210 + i * 60;
    if (x >= 70 && x <= 396 && y >= by - 8 && y <= by + 56) idx = i;
  }
  if (idx < 0) return;
  if ((uint8_t)idx == typeCorrect) {
    gameScore++;
    sfxPlay(SFX_MINIGAME_OK);
    nextTypeQuestion();
  } else {
    if (++gameMisses >= training::startingLives) finishTypeGame();
    else sfxPlay(SFX_MINIGAME_BAD);
  }
}

void stepGame() {
  float grav = 1.14f + gameScore * 0.046f;
  if (gameScore >= 5) grav += 0.14f;
  if (gameScore >= 12) grav += 0.18f;
  if (grav > 2.10f) grav = 2.10f;
  ballVX += sinf((millis() + gameScore * 97) * 0.018f) * 0.11f;
  if (random(100) < 7) ballVX += ((int)random(7) - 3) * 0.22f;
  ballVY += grav;
  ballX += ballVX;
  ballY += ballVY;
  // rebote en la pared circular
  float dx = ballX - CX, dy = ballY - CY;
  float d = sqrtf(dx * dx + dy * dy);
  if (d > 205) {
    float nx = dx / d, ny = dy / d;
    float dot = ballVX * nx + ballVY * ny;
    if (dot > 0) {
      ballVX = (ballVX - 2 * dot * nx) * 1.05f;
      ballVY = (ballVY - 2 * dot * ny) * 0.88f;
      ballVX += ((int)random(9) - 4) * 0.18f;
      sfxPlay(SFX_BALL_BOUNCE);
    }
    ballX = CX + nx * 205;
    ballY = CY + ny * 205;
  }
  if (ballY > 384) {  // al suelo
    if (++gameMisses >= 3) {
      gameNewHi = (gameScore > pet.gameHi);
      pet.playResult(gameScore);  // actualiza el record y da felicidad
      sfxPlay(gameNewHi && gameScore > 0 ? SFX_MEDAL : SFX_LEVEL);
      gameOverUntil = millis() + 4000;
    } else {
      respawnBall();
      sfxPlay(SFX_BALL_MISS);
    }
  }
  // el bicho la sigue por abajo
  float chase = (ballX - gamePetX) * 0.12f;
  if (chase > 7) chase = 7;
  if (chase < -7) chase = -7;
  gamePetX += chase;
}

// ---------- saco de entrenamiento (entrena la fuerza) ----------

void startSack() {
  if (pet.isEgg() || pet.sleeping || pet.ceremony) return;
  sackOpen = true;
  sackUntil = millis() + 10000;
  sackOverUntil = 0;
  sackHits = 0;
  sackShake = 0;
  sackNewHi = false;
  sfxPlay(SFX_GAME_START);
}

void sackTap() {
  if (deadlineReached(millis(), sackUntil)) return;  // ya termino el tiempo
  sackHits++;
  sackShake = 16;  // sacude el saco
  if ((sackHits & 1) == 1) sfxPlay(SFX_PLAY);
}

void drawGameScene();  // prototipo (definida mas abajo)
const char *battleTypeName(uint8_t type);
uint16_t battleTypeColor(uint8_t type);

void renderSack() {
  uint32_t now = millis();
  drawGameScene();  // fondo del habitat
  bool night = sceneHour() < 6 || sceneHour() >= 20;
  uint16_t ink = night ? UI_INK_NIGHT : UI_INK;

  // pantalla de resultado
  if (sackOverUntil) {
    if (deadlineReached(now, sackOverUntil)) { sackOpen = false; return; }
    char b[20];
    snprintf(b, sizeof(b), T(S_HITS_FMT), sackHits);
    pen.setTextColor(ink);
    pen.setTextSize(4);
    pen.setCursor(CX - strlen(b) * 12, 150);
    pen.print(b);
    char g[18];
    snprintf(g, sizeof(g), T(S_STR_GAIN_FMT), sackGain);
    pen.setTextColor(UI_BAR_BAD);
    pen.setTextSize(3);
    pen.setCursor(CX - strlen(g) * 9, 210);
    pen.print(g);
    pen.setTextSize(2);
    if (sackNewHi && sackHits > 0) {
      pen.setTextColor(UI_BAR_WARN);
      pen.setCursor(CX - strlen(T(S_NEW_RECORD)) * 6, 256);
      pen.print(T(S_NEW_RECORD));
    } else {
      char r[18];
      snprintf(r, sizeof(r), T(S_RECORD_FMT), pet.strHi);
      pen.setTextColor(ink);
      pen.setCursor(CX - strlen(r) * 6, 256);
      pen.print(r);
    }
    flushStampedFrame();
    return;
  }

  // se acabaron los 10 s: aplicar entrenamiento
  if (deadlineReached(now, sackUntil)) {
    sackNewHi = (sackHits > pet.strHi);
    sackGain = pet.trainStrength(sackHits);
    sfxPlay(sackNewHi ? SFX_MEDAL : SFX_PLAY);
    sackOverUntil = now + 3500;
    flushStampedFrame();
    return;
  }

  // aporreo activo
  sackShake *= 0.84f;
  int off = (int)(sackShake * sinf(now * 0.05f));
  int sx = CX + off, top = 86, sy = 150;
  gfx->fillRect(CX - 3, 56, 6, top - 56, ink);          // gancho/cuerda
  gfx->fillRect(sx - 4, top - 30, 8, 34, ink);          // cadena
  gfx->fillRoundRect(sx - 42, top, 84, 150, 26, C565(0xb5, 0x3a, 0x3a));  // saco
  gfx->fillRoundRect(sx - 42, top, 84, 22, 18, C565(0x7e, 0x28, 0x28));   // tapa
  gfx->drawRoundRect(sx - 42, top, 84, 150, 26, ink);
  gfx->fillRect(sx - 42, top + 70, 84, 4, C565(0x7e, 0x28, 0x28));        // costura

  // contador de golpes
  char buf[8];
  snprintf(buf, sizeof(buf), "%u", sackHits);
  pen.setTextColor(ink);
  pen.setTextSize(6);
  pen.setCursor(CX - strlen(buf) * 18, 268);
  pen.print(buf);

  pen.setTextSize(2);
  pen.setCursor(CX - strlen(T(S_HIT_FAST)) * 6, 322);
  pen.print(T(S_HIT_FAST));

  // barra de tiempo
  uint32_t left = sackUntil - now;
  int bw = 280, fw = (int)((uint32_t)bw * left / 10000);
  gfx->fillRoundRect(CX - bw / 2, 350, bw, 16, 5, UI_TRACK);
  if (fw > 2) gfx->fillRoundRect(CX - bw / 2, 350, fw, 16, 5, UI_BAR_OK);

  flushStampedFrame();
}

// fondo del minijuego: hatibat del bicho (cielo por hora + suelo del bioma)
void drawGameScene() {
  int hh = sceneHour();
  bool night = hh < 6 || hh >= 20;
  uint16_t top, bot;
  if (night)       { top = C565(0x0c, 0x12, 0x24); bot = C565(0x1e, 0x26, 0x46); }
  else if (hh < 8) { top = C565(0xd1, 0x6a, 0x86); bot = C565(0xf3, 0xb8, 0x7c); }
  else if (hh < 18){ top = C565(0x8f, 0xc8, 0xea); bot = C565(0xdc, 0xee, 0xe6); }
  else             { top = C565(0xc7, 0x5a, 0x4a); bot = C565(0xf0, 0xae, 0x64); }
  int hor = 376;
  for (int y = 0; y < hor; y += 8)
    gfx->fillRect(0, y, 466, 8, lerp565(top, bot, y, hor));
  if(!night) {
    pocket::View sky{gfx->getFramebuffer()};
    for(int x:{61,353}) {
      sky.oval(x,137,30,10,0xffdb);
      sky.oval(x+21,130,21,15,0xffdb);
      sky.oval(x+43,137,20,10,0xffdb);
    }
  }
  if (night)
    for (auto &st : STARS) gfx->fillRect(st[0], st[1], 4, 4, UI_WHITE);
  uint8_t bio = pet.isEgg() ? 0 : DEX_TBL[pet.speciesId].biome;
  uint16_t soil = BIOME_SOIL[bio < 6 ? bio : 0];
  if (night) soil = lerp565(soil, C565(0x16, 0x1c, 0x30), 9, 16);
  gfx->fillRect(0, hor, 466, 466 - hor, soil);
}

void drawGameResult(const char *recordFmt, uint16_t record, StrId gainFmt) {
  drawGameScene();
  if (deadlineReached(millis(), gameOverUntil)) {
    gameOpen = false;
    return;
  }
  pocket::View v{gfx->getFramebuffer()};
  v.panel({56,108,354,215},28,pocket::ink);
  char score[36],gain[40],recordText[36];
  snprintf(score,sizeof score,T(S_SCORE_FMT),gameScore);
  if(gameMode==0) snprintf(gain,sizeof gain,"%s",T(gameScore>=10?S_GREAT_JOY:S_PLUS_JOY));
  else snprintf(gain,sizeof gain,T(gainFmt),gameGain);
  snprintf(recordText,sizeof recordText,recordFmt,record);
  v.label(CX,162,315,32,score,pocket::cream);
  v.label(CX,221,310,25,gain,pocket::mint);
  v.label(CX,276,310,22,gameNewHi && gameScore>0?T(S_NEW_RECORD):recordText,pocket::gold);
  flushStampedFrame();
}

void renderCatchGame() {
  uint32_t now = millis();
  if (gameOverUntil) {
    drawGameResult(T(S_RECORD_FMT), pet.catchHi, S_SPD_GAIN_FMT);
    return;
  }
  if (deadlineReached(now, catchUntil) || gameMisses >= 3) {
    finishCatchGame();
    return;
  }
  if (deadlineReached(now, catchTargetUntil)) {
    if (++gameMisses >= 3) {
      finishCatchGame();
      return;
    }
    spawnCatchTarget();
  }
  drawGameScene();
  bool night = sceneHour() < 6 || sceneHour() >= 20;
  uint16_t ink = night ? UI_INK_NIGHT : UI_INK;
  pen.setTextColor(ink);
  pen.setTextSize(3);
  pen.setCursor(CX - strlen(T(S_CATCH_TITLE)) * 9, 32);
  pen.print(T(S_CATCH_TITLE));
  char score[16], rec[16];
  snprintf(score, sizeof(score), T(S_SCORE_FMT), gameScore);
  snprintf(rec, sizeof(rec), T(S_REC_FMT), pet.catchHi);
  pen.setTextSize(2);
  pen.setCursor(50, 78);
  pen.print(score);
  pen.setCursor(294, 78);
  pen.print(rec);
  for (int i = 0; i < 3; i++) {
    if (i < 3 - gameMisses) gfx->fillCircle(180 + i * 28, 104, 6, UI_BAR_BAD);
    else gfx->drawCircle(180 + i * 28, 104, 6, UI_TRACK);
  }
  const char *const *icon = catchIcon == 0 ? SPR_ICON_FOOD : (catchIcon == 1 ? SPR_ICON_BERRY_B : SPR_ICON_BERRY_G);
  gfx->fillCircle(catchX, catchY, 34, UI_WHITE);
  gfx->drawCircle(catchX, catchY, 36, UI_BAR_WARN);
  drawMap(icon, 16, catchX - 24, catchY - 24, 3, false);
  int bw = 280;
  int fw = (int)((uint32_t)bw * (catchUntil - now) / 20000);
  if (fw < 0) fw = 0;
  gfx->fillRoundRect(CX - bw / 2, 362, bw, 16, 5, UI_TRACK);
  if (fw > 2) gfx->fillRoundRect(CX - bw / 2, 362, fw, 16, 5, UI_BAR_OK);
  uint32_t ht = millis() - hitTime;
  if (hitTime && ht < 220) gfx->drawCircle((int)hitX, (int)hitY, 42 + ht / 8, UI_BAR_WARN);
  flushStampedFrame();
}

void stepMemoGame() {
  uint32_t now = millis();
  if (memoFailUntil) {
    if (deadlineReached(now, memoFailUntil)) {
      memoFailUntil = 0;
      memoHintPad = -1;
      finishMemoGame();
    }
    return;
  }
  if (!memoShowing || deadlineActive(now, memoNextAt)) return;
  if (memoActivePad >= 0) {
    memoActivePad = -1;
    memoShow++;
    if (memoShow >= memoLen) {
      memoShowing = false;
      memoInput = 0;
      memoTurnUntil = now + 520;
    } else {
      memoNextAt = now + 150;
    }
    return;
  }
  memoActivePad = memoSeq[memoShow];
  memoPadSound((uint8_t)memoActivePad);
  memoNextAt = now + 480;
}

void renderMemoGame() {
  if (gameOverUntil) {
    drawGameResult(T(S_RECORD_FMT), pet.memoHi, S_DEF_GAIN_FMT);
    return;
  }
  stepMemoGame();
  drawGameScene();
  bool night = sceneHour() < 6 || sceneHour() >= 20;
  uint16_t ink = night ? UI_INK_NIGHT : UI_INK;
  char roundBuf[18], rec[16];
  snprintf(roundBuf, sizeof(roundBuf), T(S_ROUND_FMT), memoRounds + 1);
  snprintf(rec, sizeof(rec), T(S_REC_FMT), pet.memoHi);
  pen.setTextColor(ink);
  pen.setTextSize(3);
  pen.setCursor(CX - strlen(W(W_GUARD_GAME)) * 9, 34);
  pen.print(W(W_GUARD_GAME));
  pen.setTextSize(2);
  pen.setCursor(60, 82);
  pen.print(roundBuf);
  pen.setCursor(310, 82);
  pen.print(rec);
  const int16_t px[4] = { 142, 324, 142, 324 };
  const int16_t py[4] = { 164, 164, 318, 318 };
  const uint16_t col[4] = { UI_BAR_BAD, UI_BAR_WARN, 0x4C98, UI_BAR_OK };
  int active = memoShowing ? memoActivePad : (memoFailUntil ? memoHintPad : -1);
  for (int i = 0; i < 4; i++) {
    uint16_t fill = i == active ? lerp565(col[i], UI_WHITE, 5, 8) : col[i];
    gfx->fillCircle(px[i], py[i], 48, fill);
    gfx->drawCircle(px[i], py[i], 52, ink);
    if (i == active) {
      int pulse = 56 + (int)((millis() / 70) % 5);
      gfx->drawCircle(px[i], py[i], pulse, col[i]);
    }
    if (i == memoFlashPad && deadlineActive(millis(), memoFlashUntil)) {
      gfx->drawCircle(px[i], py[i], 60, memoFlashGood ? UI_BAR_OK : UI_BAR_BAD);
      gfx->drawCircle(px[i], py[i], 64, memoFlashGood ? UI_BAR_OK : UI_BAR_BAD);
    }
  }
  char phase[28];
  if (memoFailUntil) snprintf(phase, sizeof(phase), "%s", T(S_MEMO_WRONG));
  else if (memoShowing) snprintf(phase, sizeof(phase), "%s", T(S_MEMO_WATCH));
  else snprintf(phase, sizeof(phase), T(S_MEMO_TURN_FMT), memoInput + 1, memoLen);
  // Freier Streifen zwischen den oberen und unteren Pads: dadurch bleibt die
  // Anleitung auf dem runden Display klar lesbar und liegt nicht auf Farben.
  gfx->fillRoundRect(78, 230, 310, 24, 7, night ? UI_BG_NIGHT : UI_BG_DAY);
  gfx->drawRoundRect(78, 230, 310, 24, 7, ink);
  pen.setTextColor(memoFailUntil ? UI_BAR_BAD : (memoShowing ? UI_BAR_WARN : UI_BAR_OK));
  pen.setTextSize(2);
  pen.setCursor(CX - (int)strlen(phase) * 6, 234);
  pen.print(phase);
  flushStampedFrame();
}

void renderCleanGame() {
  uint32_t now = millis();
  if (gameOverUntil) {
    drawGameResult(T(S_RECORD_FMT), pet.cleanHi, S_HYG_GAIN_FMT);
    return;
  }
  if (deadlineReached(now, cleanUntil) || gameMisses >= training::startingLives) {
    finishCleanGame();
    return;
  }
  if (deadlineReached(now, cleanSpawnAt)) {
    if (cleanActive < 4) spawnCleanSpot();
    cleanSpawnAt = now + training::delayMs(720 - (gameScore > 12 ? 260 : gameScore * 20),gameLevel);
  }
  drawGameScene();
  bool night = sceneHour() < 6 || sceneHour() >= 20;
  uint16_t ink = night ? UI_INK_NIGHT : UI_INK;
  pen.setTextColor(ink);
  pen.setTextSize(3);
  pen.setCursor(CX - strlen(T(S_CLEAN_TITLE)) * 9, 32);
  pen.print(T(S_CLEAN_TITLE));
  char score[16], rec[16];
  snprintf(score, sizeof(score), T(S_SCORE_FMT), gameScore);
  snprintf(rec, sizeof(rec), T(S_REC_FMT), pet.cleanHi);
  pen.setTextSize(2);
  pen.setCursor(50, 78);
  pen.print(score);
  pen.setCursor(294, 78);
  pen.print(rec);
  int lives=training::startingLives;
  for (int i = 0; i < lives; i++) {
    if (i < lives - gameMisses) gfx->fillCircle(233 + (2*i-lives+1)*14, 104, 6, UI_BAR_BAD);
    else gfx->drawCircle(233 + (2*i-lives+1)*14, 104, 6, UI_TRACK);
  }
  for (uint8_t i = 0; i < 4; i++) {
    if (!cleanAlive[i]) continue;
    gfx->fillCircle(cleanX[i], cleanY[i], 26, C565(0x8a, 0x66, 0x45));
    gfx->drawCircle(cleanX[i], cleanY[i], 28, UI_INK);
    gfx->fillCircle(cleanX[i] - 8, cleanY[i] - 8, 5, C565(0x62, 0x45, 0x2e));
    gfx->fillCircle(cleanX[i] + 10, cleanY[i] + 4, 6, C565(0x62, 0x45, 0x2e));
  }
  int bw = 280;
  int fw = (int)((uint32_t)bw * (cleanUntil - now) / 18000);
  if (fw < 0) fw = 0;
  gfx->fillRoundRect(CX - bw / 2, 362, bw, 16, 5, UI_TRACK);
  if (fw > 2) gfx->fillRoundRect(CX - bw / 2, 362, fw, 16, 5, UI_BAR_OK);
  uint32_t ht = millis() - hitTime;
  if (hitTime && ht < 220) gfx->drawCircle((int)hitX, (int)hitY, 42 + ht / 8, UI_BAR_OK);
  flushStampedFrame();
}

void renderTypeGame() {
  uint32_t now = millis();
  if (gameOverUntil) {
    drawGameResult(T(S_RECORD_FMT), pet.typeHi, S_ATK_GAIN_FMT);
    return;
  }
  if (deadlineReached(now, typeUntil)) {
    if (++gameMisses >= training::startingLives) {
      finishTypeGame();
      return;
    }
    sfxPlay(SFX_MINIGAME_BAD);
    nextTypeQuestion();
  }
  drawGameScene();
  bool night = sceneHour() < 6 || sceneHour() >= 20;
  uint16_t ink = night ? UI_INK_NIGHT : UI_INK;
  pen.setTextColor(ink);
  pen.setTextSize(3);
  pen.setCursor(CX - strlen(T(S_TYPE_TITLE)) * 9, 32);
  pen.print(T(S_TYPE_TITLE));
  char score[16], rec[16];
  snprintf(score, sizeof(score), T(S_SCORE_FMT), gameScore);
  snprintf(rec, sizeof(rec), T(S_REC_FMT), pet.typeHi);
  pen.setTextSize(2);
  pen.setCursor(50, 78);
  pen.print(score);
  pen.setCursor(294, 78);
  pen.print(rec);
  int lives=training::startingLives;
  for (int i = 0; i < lives; i++) {
    if (i < lives - gameMisses) gfx->fillCircle(233 + (2*i-lives+1)*14, 104, 6, UI_BAR_BAD);
    else gfx->drawCircle(233 + (2*i-lives+1)*14, 104, 6, UI_TRACK);
  }

  const char *enemy = battleTypeName(typeEnemy);
  gfx->fillRoundRect(118, 126, 230, 54, 14, lerp565(battleTypeColor(typeEnemy), UI_WHITE, 4, 8));
  gfx->drawRoundRect(118, 126, 230, 54, 14, ink);
  pen.setTextColor(UI_INK);
  pen.setTextSize(3);
  pen.setCursor(CX - strlen(enemy) * 9, 143);
  pen.print(enemy);

  for (int i = 0; i < 3; i++) {
    int bx = 88;
    int by = 210 + i * 60;
    const char *label = battleTypeName(typeChoice[i]);
    gfx->fillRoundRect(bx, by, 290, 48, 12, lerp565(battleTypeColor(typeChoice[i]), UI_WHITE, 5, 8));
    gfx->drawRoundRect(bx, by, 290, 48, 12, ink);
    pen.setTextColor(UI_INK);
    pen.setTextSize(2);
    pen.setCursor(bx + (290 - (int)strlen(label) * 12) / 2, by + 17);
    pen.print(label);
  }
  int bw = 280;
  int fw = (int)((uint32_t)bw * (typeUntil - now) / training::delayMs(4200,gameLevel));
  if (fw < 0) fw = 0;
  gfx->fillRoundRect(CX - bw / 2, 392, bw, 14, 5, UI_TRACK);
  if (fw > 2) gfx->fillRoundRect(CX - bw / 2, 392, fw, 14, 5, UI_BAR_OK);
  flushStampedFrame();
}

// Every clip keeps the size of the standing pose, so a creature does not grow when it walks or lies down.
// Only a clip much longer or taller than that pose is made smaller, the same for all its frames.
void drawPetClip(pocket::View v, uint8_t act, const uint8_t *frame, int x, int ground, int maxW, int maxH) {
  const PmdAct &a=pmd.acts[act],&idle=pmd.acts[PMD_IDLE];
  if (act==PMD_IDLE || !idle.frames) {
    v.sprite(frame,pmd.pal,a.w,a.h,x,ground,maxW,maxH,pet.look());
    return;
  }
  const pocket::Rect standing=pocket::View::opaque(idle.data,idle.w,idle.h);
  if (!standing.w) return;
  int w=1,h=1;
  for (int i=0;i<a.frames;i++) {
    const pocket::Rect in=pocket::View::opaque(a.data+i*a.w*a.h,a.w,a.h);
    w=max(w,in.w);
    h=max(h,in.h);
  }
  const int tall=pocket::View::fitHeight(standing,maxW,maxH);
  const int fit=min(tall,min(maxW*5/4*standing.h/w,maxH*5/4*standing.h/h));
  v.clip(frame,pmd.pal,a.w,a.h,standing,x,ground,maxW*fit/tall,maxH*fit/tall,pet.look(),78,false,false);
}

// Draws the companion at x with its feet on y, for the shared game screens.
auto companionActor(pocket::View v, uint32_t now) {
  return [v,now](int x,int y,int size,int dir) mutable {
    int id=dir>0?PMD_WALKR:dir<0?PMD_WALKL:PMD_IDLE;
    if(!pmd.has(id)){id=PMD_IDLE;y-=pet_motion::hop(now*2,size/10);}
    if(!pmd.has(id)){balls::portrait(v,thumbs.get(pet.speciesId),x,y-size/2,size);return;}
    const PmdAct &a=pmd.acts[id];
    const uint8_t *frame=a.data+pmdFrameAt(a,dir?now*2:now,true)*a.w*a.h;
    drawPetClip(v,id,frame,x,y,size,size);
  };
}

void renderChess() {
  chessGame->dirty=false;
  pocket::View v{gfx->getFramebuffer()};
  if(chessAtTable) {
    chessui::drawTable(v,chessLink,[&](int16_t species,int x,int y,int size){balls::portrait(v,thumbs.get(species),x,y,size);});
  } else if(chessGame->summary()) {
    chessui::drawSummary(v,*chessGame,companionActor(v,millis()),chessDefence,chessJoy);
    chessGame->dirty=true;  // the companion moves
  } else chessui::drawPlay(v,*chessGame);
  flushStampedFrame();
}

uint16_t arcadeBest() {
  const bool boat=arcade.mode==training::Boat;
  if(arcade.level==training::Endless)return boat?pet.boatEndlessHi:pet.runEndlessHi;
  return arcade.mode==training::Run?pet.gameHi:arcade.mode==training::Rain?pet.catchHi:boat?pet.boatHi:pet.memoHi;
}

void finishArcade() {
  auto &r=arcade;
  const bool endless=r.level==training::Endless;
  gameNewHi=r.points>arcadeBest();
  int before=r.mode==training::Guard?pet.trDef:pet.trSpe;
  if(endless)pet.applyRaceResult(r.points,r.mode==training::Boat?pet.boatEndlessHi:pet.runEndlessHi);
  else if(r.mode==training::Boat)pet.applyRaceResult(r.points,pet.boatHi);
  else if(r.mode==training::Run)pet.playResult(r.points);
  else if(r.mode==training::Rain)pet.applyCatchResult(r.points);
  else pet.applyMemoResult(r.points);
  gameGain=(r.mode==training::Guard?pet.trDef:pet.trSpe)-before;
  lockTouchBrief(450);
  sfxPlay(gameNewHi?SFX_MEDAL:SFX_LEVEL);
}

void renderTraining() {
  const uint32_t now=millis();
  auto &r=arcade;
  if(r.phase==training::Playing){
    lastInteract=now;
    int score=r.points, lives=r.lives;
    r.tick(now,imuTiltX(),imuTiltY());
    if(r.phase==training::Result)finishArcade();
    else if(score!=r.points)sfxPlay(SFX_MINIGAME_OK);
    else if(lives!=r.lives)sfxPlay(SFX_DENY);
  }
  pocket::View v{gfx->getFramebuffer()};
  training::paint(v,r,companionActor(v,now),arcadeBest(),gameGain,gameNewHi);
  flushStampedFrame();
}

void renderGame() {
  if(chessOpen()){renderChess();return;}
  if(gameMode>=5){renderTraining();return;}
  // sin fillScreen(NEGRO): drawGameScene cubre los 466x466 completos. Si el
  // DMA del flush anterior aun lee el buffer, vera contenido valido (no negro
  // a medio pintar), que era el parpadeo a 25 fps.
  bool night = sceneHour() < 6 || sceneHour() >= 20;
  uint16_t ink = night ? UI_INK_NIGHT : UI_INK;

  if (gameMode == 1) {
    renderCatchGame();
    return;
  }
  if (gameMode == 2) {
    renderMemoGame();
    return;
  }
  if (gameMode == 3) {
    renderCleanGame();
    return;
  }
  if (gameMode == 4) {
    renderTypeGame();
    return;
  }

  if (gameOverUntil) {
    drawGameResult(T(S_RECORD_FMT),pet.gameHi,S_PLUS_JOY);
    return;
  }

  drawGameScene();
  stepGame();

  // marcador, record y vidas
  char buf[8];
  snprintf(buf, sizeof(buf), "%u", gameScore);
  pen.setTextColor(ink);
  pen.setTextSize(4);
  pocket::View v{gfx->getFramebuffer()};
  pages::heading(v,buf);
  char rec[12];
  snprintf(rec, sizeof(rec), T(S_REC_FMT), pet.gameHi);
  pen.setTextSize(2);
  pen.setCursor(CX - strlen(rec) * 6, 76);
  pen.print(rec);
  for (int i = 0; i < 3; i++) {
    if (i < 3 - gameMisses) gfx->fillCircle(180 + i * 28, 104, 6, UI_BAR_BAD);
    else gfx->drawCircle(180 + i * 28, 104, 6, UI_TRACK);
  }

  if (pmd.loaded) {
    uint8_t act = (ballX > gamePetX + 4) ? PMD_WALKR : (ballX < gamePetX - 4) ? PMD_WALKL : PMD_IDLE;
    if (!pmd.has(act)) act = PMD_IDLE;
    drawPmdAct(act, (int)gamePetX, 394, millis(), true, false, 3);
  } else if (mon.loaded) {
    int s = (mon.h * 2 > 130) ? 1 : 2;
    int w = mon.w * s, h = mon.h * s;
    uint16_t fm = mon.frameMs ? mon.frameMs : 100;
    uint16_t fi = (millis() / fm) % mon.frames;
    const uint8_t *fr = mon.data + (uint32_t)fi * mon.w * mon.h;
    int px = (int)gamePetX - w / 2, py = 394 - h;
    for (int r = 0; r < mon.h; r++)
      for (int c = 0; c < mon.w; c++) {
        uint8_t idx = fr[r * mon.w + c];
        if (idx == 0xFF) continue;
        gfx->fillRect(px + c * s, py + r * s, s, s, mon.pal[idx]);
      }
  }

  // anillo de impacto que se expande y desvanece (feedback suave del golpe)
  uint32_t ht = millis() - hitTime;
  if (hitTime && ht < 260) {
    int rad = 22 + (int)(ht / 6);
    gfx->drawCircle((int)hitX, (int)hitY, rad, C565(0xff, 0xe7, 0x9f));
    gfx->drawCircle((int)hitX, (int)hitY, rad - 2, C565(0xff, 0xd9, 0x8a));
  }

  // la pokeball
  drawMap(SPR_ICON_PLAY, 16, (int)ballX - 24, (int)ballY - 24, 3, false);

  flushStampedFrame();
}

// ---------- combate salvaje manual ----------

uint16_t battleHpFor(const BattleStats &stats) {
  return stats.hp ? stats.hp : (uint16_t)(30 + stats.level * 5 + stats.def);
}

BattleStats petBattleStats() {
  BattleStats stats = {};
  stats.level = pet.level();
  stats.atk = pet.atkStat();
  stats.def = pet.defStat();
  stats.spe = pet.speStat();
  stats.hp = 0;
  if (!pet.isEgg() && pet.speciesId >= 1 && pet.speciesId <= PET_COUNT) {
    stats.type1 = DEX_TBL[pet.speciesId].type1;
    stats.type2 = DEX_TBL[pet.speciesId].type2;
  }
  return stats;
}

void scheduleNextWild(uint32_t now) {
  lastWildEventAt = now ? now : 1;
  nextWildEligible = now + WILD_COOLDOWN_MS;
}

bool mainScreenReadyForWild() {
  if (screenOff || pet.awaitingStarter() || pet.isEgg() || pet.sleeping || pet.ceremony) return false;
  if (battleOpen || gameOpen || gameMenuOpen || sackOpen || cardOpen || galleryOpen || kbOpen || clockOpen || helpOpen) return false;
  if (feedMenuUntil || confirmUntil || choiceKind || bathUntil || petEventUntil) return false;
  if (pet.evolving() || pet.wantEvolveButton() || pet.canRunawayNow() || pet.wantFarewellButton()) return false;
  return true;
}

// Pierwsze uruchomienie (takze po aktualizacji starego save'a): obowiazkowy nick trenera.
void maybeAskTrainerName() {
  // Start with the region picker. Ask for the trainer name after the choice.
  if (pet.awaitingStarter() || pet.hasTrainer() || kbOpen || screenOff) return;
  if (battleOpen || gameOpen || gameMenuOpen || sackOpen || cardOpen || galleryOpen || clockOpen || helpOpen) return;
  if (feedMenuUntil || confirmUntil || choiceKind || bathUntil || wildPromptUntil || petEventUntil) return;
  if (pet.evolving() || pet.ceremony) return;
  openKeyboard(1);
}

void offerWildPrompt(uint32_t now, int16_t cand) {
  wildPromptDex = cand;
  wildPromptLevel = wildLevelFor(pet.level(), (uint8_t)random(100));
  wildPromptShiny = rollShiny();
  wildPromptUntil = now + WILD_PROMPT_MS;
  scheduleNextWild(now);
  sfxPlay(SFX_MENU);
}

// Zalicza kroki do licznika spotkania; po osiagnieciu celu czeka na wolny ekran glowny.
void trackStepEncounter(uint16_t walked) {
  if (!walked || stepEncounterPending) return;
  if (pet.isEgg() || pet.sleeping || pet.awaitingStarter()) return;
  if (stepsToEncounter == 0) stepsToEncounter = stepEncounterGoal((uint8_t)random(100));
  if (stepEncounterAdvance(stepsToEncounter, walked)) stepEncounterPending = true;
}

bool maybeOfferStepEncounter(uint32_t now) {
  if (!stepEncounterPending || wildPromptUntil) return false;
  if (!pet.restedForWildBattle()) return false;  // spotkanie poczeka, az stworek odpocznie
  if (lastWildEventAt && now - lastWildEventAt < STEP_ENCOUNTER_MIN_GAP_MS) return false;
  if (!mainScreenReadyForWild()) return false;
  stepEncounterPending = false;
  stepsToEncounter = stepEncounterGoal((uint8_t)random(100));
  offerWildPrompt(now, rollWild());
  return true;
}

void maybeOfferWildEncounter(uint32_t now) {
  if (nextWildEligible == 0) {
    scheduleNextWild(now);
    return;
  }
  if (wildPromptUntil) return;
  if (now - lastWildCheck < WILD_CHECK_MS) return;
  lastWildCheck = now;
  if (deadlineActive(now, nextWildEligible)) return;
  if (!mainScreenReadyForWild() || !pet.restedForWildBattle()) return;
  int16_t cand = rollWild();
  uint8_t phase = currentDayPhase();
  uint8_t chance = (phase == 3) ? 4 : (phase == 0 ? 7 : 8);
  if (phase == 3 && cand >= 1 && cand <= DEX_COUNT) {
    const DexEntry &d = DEX_TBL[cand];
    if (d.type1 == TYPE_GHOST || d.type2 == TYPE_GHOST ||
        d.type1 == TYPE_POISON || d.type2 == TYPE_POISON) chance = 8;
  }
  if ((uint8_t)random(100) >= chance) return;

  offerWildPrompt(now, cand);
}

void scheduleNextPetEvent(uint32_t now) {
  nextPetEventEligible = now + PET_EVENT_COOLDOWN_MS;
}

bool mainScreenReadyForPetEvent() {
  if (screenOff || pet.awaitingStarter() || pet.isEgg() || pet.sleeping || pet.ceremony) return false;
  if (battleOpen || gameOpen || gameMenuOpen || sackOpen || cardOpen || galleryOpen || kbOpen || clockOpen || helpOpen) return false;
  if (feedMenuUntil || confirmUntil || choiceKind || bathUntil || wildPromptUntil) return false;
  if (pet.evolving() || pet.wantEvolveButton() || pet.canRunawayNow() || pet.wantFarewellButton()) return false;
  return true;
}

void maybeOfferPetEvent(uint32_t now) {
  if (nextPetEventEligible == 0) {
    scheduleNextPetEvent(now);
    return;
  }
  if (petEventUntil) {
    if (deadlineReached(now, petEventUntil)) petEventUntil = 0;
    return;
  }
  if (now - lastPetEventCheck < PET_EVENT_CHECK_MS) return;
  lastPetEventCheck = now;
  if (deadlineActive(now, nextPetEventEligible)) return;
  if (!mainScreenReadyForPetEvent()) return;
  uint8_t phase = currentDayPhase();
  uint8_t chance = (phase == 0) ? 14 : (phase == 3 ? 8 : 10);
  if ((uint8_t)random(100) >= chance) return;

  petEventType = (uint8_t)random(3);
  petEventUntil = now + PET_EVENT_PROMPT_MS;
  scheduleNextPetEvent(now);
  sfxPlay(SFX_EVENT_SPARKLE);
}

bool inPetEventHit(int16_t x, int16_t y) {
  int16_t ex = 365, ey = 209;
  int dx = x - ex, dy = y - ey;
  return dx * dx + dy * dy <= 41 * 41;
}

void acceptPetEvent() {
  uint8_t type = petEventType;
  petEventUntil = 0;
  scheduleNextPetEvent(millis());
  if (!pet.applyPetEvent(type)) return;
  StrId msg = S_EVENT_FOUND;
  if (type == PET_EVENT_HEART) msg = S_EVENT_PET;
  else if (type == PET_EVENT_SPARKLE) msg = S_EVENT_LUCKY;
  snprintf(petEventMsg, sizeof(petEventMsg), "%s", T(msg));
  petEventFeedbackUntil = millis() + 1800;
  sfxPlay(type == PET_EVENT_BERRY ? SFX_EAT : (type == PET_EVENT_SPARKLE ? SFX_EVENT_SPARKLE : SFX_HEART));
}

bool mainScreenReadyForShake() {
  if (screenOff || pet.awaitingStarter() || pet.isEgg() || pet.sleeping || pet.ceremony) return false;
  if (battleOpen || gameOpen || gameMenuOpen || sackOpen || galleryOpen || kbOpen || clockOpen || helpOpen) return false;
  if (feedMenuUntil || confirmUntil || choiceKind || bathUntil) return false;
  if (pet.evolving()) return false;
  return true;
}

void maybeOfferMorning(uint32_t now) {
  if (morningUntil) {
    if (deadlineReached(now, morningUntil)) morningUntil = 0;
    return;
  }
  if (screenOff || pet.awaitingStarter() || pet.ceremony) return;
  if (battleOpen || gameOpen || gameMenuOpen || sackOpen || cardOpen || galleryOpen || kbOpen || clockOpen || helpOpen) return;
  if (feedMenuUntil || confirmUntil || choiceKind || bathUntil || wildPromptUntil || petEventUntil) return;
  if (currentDayPhase() != 0) return;
  if (!pet.takeMorningGreeting()) return;
  morningUntil = now + 2500UL;
  if (!pet.sleeping && !pet.isEgg() && audioMode() == SOUND_FULL)
    speciesChirpPlay(pet.speciesId, true);
  else if (!pet.sleeping && !pet.isEgg())
    sfxPlay(SFX_HEART);
}

void closeBattle() {
  battleOpen = false;
  battleResolved = false;
  battleCatchOffered = false;
  battleCatchTried = false;
  battleCatchDone = false;
  battleCatchSuccess = false;
  battleKeepPending = false;
  battleKept = false;
  battleBoxed = false;
  battleStoreFailed = false;
  battleRespectCatch = false;
  catchRing = {};
  wildPmd.unload();
  if (leagueFight >= 0) openAdventure(ADV_LEAGUE);
  leagueFight = -1;
  markUiDirty();
  lockTouchBrief();
}

void startBattleWith(int16_t forcedDex, uint8_t forcedLevel, int8_t forcedShiny) {
  if (!canStartWildBattle(pet.isEgg(), pet.sleeping, pet.ceremony)) return;
  wildPromptUntil = 0;
  scheduleNextWild(millis());
  if (forcedDex >= 1 && forcedDex <= DEX_COUNT) {
    battleDex = forcedDex;
    battleLevel = forcedLevel ? forcedLevel : wildLevelFor(pet.level(), (uint8_t)random(100));
  } else {
    uint8_t levelRoll = random(100);
    battleDex = rollWild();
    battleLevel = wildLevelFor(pet.level(), levelRoll);
  }
  battleShiny = forcedShiny < 0 ? rollShiny() : forcedShiny != 0;
  battlePlayer = petBattleStats();
  battleEnemy = wildBattleStats(battleDex, battleLevel);
  battleEnemy.hp = 0;
  battleResult = {};
  battlePlainMoves = false;
  battleRun = beginBattleRuntime(battlePlayer, battleEnemy);
  battleTurn = {};
  battleAnim = {};
  battleReward = {};
  battleMsg[0] = 0;
  battleLowHpWarned = false;
  battleCatchOffered = false;
  battleCatchTried = false;
  battleCatchDone = false;
  battleCatchSuccess = false;
  battleKeepPending = false;
  battleKept = false;
  battleBoxed = false;
  battleStoreFailed = false;
  battleRespectCatch = false;
  catchRing = {};
  leagueFight = -1;
  battleLoot = BAG_COUNT;
  battleBall = BAG_COUNT;
  battleResolved = false;
  battleOpen = true;
  battleDirty = true;
  wildPmd.unload();
  wildPmd.load(battleDex, battleShiny);
  sfxPlay(SFX_TAP);
  speciesChirpPlay(battleDex);
}

// Dzika walka gracza: pobiera energie albo mowi, ze stworek musi odpoczac
void startWildBattle(int16_t dex, uint8_t level, int8_t shiny) {
  if (!canStartWildBattle(pet.isEgg(), pet.sleeping, pet.ceremony)) return;
  if (!pet.spendWildBattleEnergy()) {
    wildPromptUntil = 0;
    snprintf(petEventMsg, sizeof(petEventMsg), "%s", W(W_TOO_TIRED));
    petEventFeedbackUntil = millis() + 3500;
    sfxPlay(SFX_DENY);
    return;
  }
  startBattleWith(dex, level, shiny);
}

void startBattle() {
  startWildBattle(0, 0, -1);
}

void finishBattle() {
  if (battleResolved) return;
  if (leagueFight >= 0 && battleTurn.playerWon && nextLeagueRound()) return;
  battleResolved = true;
  battleDirty = true;
  if (leagueFight >= 0) {  // osobny wynik: bez nagrod i licznikow dzikich walk
    battleReward = {};
    adventure.leagueResult((uint8_t)leagueFight, battleTurn.playerWon, leagueFirstWin);
    sfxPlay(battleTurn.playerWon ? SFX_BATTLE_WIN : SFX_BATTLE_LOSS);
    return;
  }
  if (battleTurn.playerWon) {
    bool closeWin = battleRun.playerHp <= battleRun.playerMaxHp / 3;
    battleReward = pet.applyBattleWin(battleDex, closeWin);
    adventure.met(battleDex);
    battleLoot = adventure.battleLoot((uint8_t)random(100));
    battleCatchOffered = wildCatchEligible(battleDex);
    battleRespectCatch = false;
    sfxPlay(SFX_BATTLE_WIN);
  } else {
    battleReward = {};
    pet.applyBattleLoss();
    bool closeLoss = battleRun.enemyHp > 0 && battleRun.enemyHp * 100UL <= battleRun.enemyMaxHp * 30UL;
    battleCatchOffered = closeLoss && wildCatchEligible(battleDex);
    battleRespectCatch = battleCatchOffered;
    sfxPlay(SFX_BATTLE_LOSS);
  }
}

void performBattleAction(BattleAction action) {
  if (battleResolved) return;
  battleLastAction = action;
  battleTurn = stepBattle(battleRun, action, (uint8_t)random(100));
  battleAnim.begin({battleTurn.playerMoveType != TYPE_NONE, battleTurn.playerDamage > 0},
                   {battleTurn.enemyDamage > 0 || battleTurn.playerDodged, battleTurn.enemyDamage > 0}, millis());
  if (battleTurn.restFailed) {
    snprintf(battleMsg, sizeof(battleMsg), T(S_NO_REST));
  } else if (battleTurn.counterReady) {
    snprintf(battleMsg, sizeof(battleMsg), T(S_COUNTER_READY));
  } else if (battleTurn.playerRested) {
    char healMsg[18];
    snprintf(healMsg, sizeof(healMsg), T(S_RESTED_FMT), battleTurn.playerHeal);
    snprintf(battleMsg, sizeof(battleMsg), "%s %s", healMsg, T(S_GUARD));
  } else if (battleTurn.playerDamage > 0) {
    if (battleTurn.playerTypePct > 100) snprintf(battleMsg, sizeof(battleMsg), "%s %u", T(S_EFFECTIVE), battleTurn.playerDamage);
    else if (battleTurn.playerTypePct < 100) snprintf(battleMsg, sizeof(battleMsg), "%s %u", T(S_NOT_EFFECTIVE), battleTurn.playerDamage);
    else snprintf(battleMsg, sizeof(battleMsg), T(S_HIT_FMT), battleTurn.playerDamage);
  } else if (battleTurn.enemyDodged) {
    snprintf(battleMsg, sizeof(battleMsg), T(S_ENEMY_DODGED));
  } else if (battleTurn.playerDodged) {
    snprintf(battleMsg, sizeof(battleMsg), T(S_DODGED));
  } else {
    snprintf(battleMsg, sizeof(battleMsg), T(S_MISSED));
  }
  if (battleTurn.battleEnded) {
    finishBattle();
    return;
  }
  if (!battleLowHpWarned && battleRun.playerHp > 0 && battleRun.playerHp <= battleRun.playerMaxHp * 3 / 10) {
    battleLowHpWarned = true;
    sfxPlay(SFX_LOW_HP);
  }
  if (battleTurn.restFailed) sfxPlay(SFX_DENY);
  else if (battleTurn.counterReady) sfxPlay(SFX_COUNTER);
  else if (battleTurn.playerRested) sfxPlay(SFX_REST);
  else if (action == BATTLE_ATTACK_QUICK) sfxPlay(SFX_ATTACK_QUICK);
  else if (action == BATTLE_ATTACK_HEAVY) sfxPlay(SFX_ATTACK_HEAVY);
  else if (battleTurn.playerDamage > 0 && battleTurn.playerTypePct > 100) sfxPlay(SFX_EFFECTIVE);
  else if (battleTurn.playerDamage > 0 && battleTurn.playerTypePct < 100) sfxPlay(SFX_WEAK_HIT);
  else if (battleTurn.enemyDamage > 0) sfxPlay(SFX_ENEMY_HIT);
  else sfxPlay(battleTurn.playerDamage > 0 ? SFX_PLAY : SFX_TAP);
}

// Zapis od razu przy zlapaniu: wylaczenie na ekranie wyboru nie moze zabrac stworka
void storeBattleCatch() {
  const bool room = (!petTeam.journalPending() && petTeam.firstFree()>=0) || (pokebox.writable() && !pokebox.full());
  if (petSlotEmpty(battleFresh))
    battleFresh = makeFreshSlot(battleDex, battleShiny, true, pokebox_transfer::freshUid(petTeam, pokebox),
                                (uint8_t)random(21), (uint8_t)random(21), (uint8_t)random(21));
  const auto stored = room ? pokebox_transfer::storeCaught(petTeam, pokebox, battleFresh) : pokebox_transfer::STORED_NONE;
  battleKept = stored == pokebox_transfer::STORED_TEAM;
  battleBoxed = stored == pokebox_transfer::STORED_BOX;
  battleStoreFailed = room && stored == pokebox_transfer::STORED_NONE;
}

void updateCatchRing(uint32_t now,bool pressed) {
  CatchRing::Result result=catchRing.poll(now,pressed);
  if (result==CatchRing::Waiting) return;
  battleCatchDone=true;
  const bool isNew=!dexKnown(battleDex);
  battleCatchSuccess=pet.resolveWildCatch(battleDex,result==CatchRing::Hit,battleRespectCatch,battleShiny);
  if(battleCatchSuccess) {
    adventure.caught(battleDex,isNew,battleShiny);
    if(battleRespectCatch) adventure.met(battleDex);  // po wygranej seria jest juz policzona
  }
  battleKeepPending=battleCatchSuccess;
  battleStoreFailed=false;
  battleFresh={};
  if(battleCatchSuccess) storeBattleCatch();
  galleryDirty=battleDirty=true;
  sfxPlay(battleCatchSuccess?SFX_CATCH_OK:SFX_CATCH_FAIL);
}

void battleTap(int16_t x, int16_t y) {
  if (catchRing.active) return;
  if (battleResolved) {
    if (battleKeepPending) {
      if (pocket::keep.hit(x,y)) {
        if (!battleKept && !battleBoxed) storeBattleCatch();
        battleKeepPending = !battleKept && !battleBoxed;
        lockTouchBrief(250);
        battleDirty = true;
        sfxPlay(battleKept || battleBoxed ? SFX_ITEM_USE : SFX_DENY);
      } else if (pocket::collect.hit(x,y)) {
        // resolveWildCatch already saved the collection entry, including shiny status.
        battleStoreFailed = (battleKept || battleBoxed) && !pokebox_transfer::dropCaught(petTeam, pokebox, battleFresh.uid);
        battleKeepPending = battleStoreFailed;
        if (!battleKeepPending) battleKept = battleBoxed = false;
        lockTouchBrief(250);
        battleDirty = true;
        sfxPlay(battleKeepPending ? SFX_DENY : SFX_TAP);
      }
      return;
    }
    if (battleCatchOffered && !battleCatchDone) {
      if (pages::catchNow.hit(x,y)) {
        // kula znika w chwili rzutu; pierwsza bezplatna proba zostaje bez zmian
        const uint8_t width = battleBall == BAG_GREAT_BALL ? 10 : battleBall == BAG_GOOD_BALL ? 5 : 0;
        if (width && !adventure.take((BagItem)battleBall)) { battleBall = BAG_COUNT; battleDirty = true; return; }
        if (catchRing.begin(battleDex,pet.stepCatchBonus(),millis(),width)) {
          pet.spendCatchEnergy();
          battleCatchTried=true;
          battleDirty=true;
          sfxPlay(SFX_TAP);
        }
        return;
      }
      if (ballChoice.hit(x,y)) {
        const uint8_t order[] = { BAG_COUNT, BAG_GOOD_BALL, BAG_GREAT_BALL };
        int at = battleBall == BAG_COUNT ? 0 : battleBall == BAG_GOOD_BALL ? 1 : 2;
        do at = (at + 1) % 3; while (at && !adventure.items((BagItem)order[at]));
        battleBall = order[at];
        battleDirty = true;
        sfxPlay(SFX_TAP);
        return;
      }
      if (pages::leave.hit(x,y)) {
        battleCatchDone = true;
        battleCatchTried = false;
        battleDirty = true;
        sfxPlay(SFX_TAP);
        return;
      }
      return;
    }
    if (pages::closeResult.hit(x,y)) closeBattle();
    return;
  }
  BattleAction action;
  if (pocket::menu.hit(x,y)) {
    battlePlainMoves = !battlePlainMoves;
    sfxPlay(SFX_MENU);
  } else if (pocket::escape.hit(x,y)) {
    closeBattle();
    sfxPlay(SFX_TAP);
  } else if (pocket::actionAt(battleRun.player,battlePlainMoves,x,y,action)) {
    performBattleAction(action);
  }
}

void battleRewardText(char *buf, size_t len) {
  if (battleReward.amount == 0) { buf[0] = 0; return; }
  StrId fmt = S_SPD_GAIN_FMT;
  if (battleReward.stat == BATTLE_REWARD_ATK) fmt = S_ATK_GAIN_FMT;
  else if (battleReward.stat == BATTLE_REWARD_DEF) fmt = S_DEF_GAIN_FMT;
  snprintf(buf, len, T(fmt), battleReward.amount);
}

const char *battleTypeName(uint8_t type) {
  static const char *const TYPE_NAMES[][19] = {
    { "", "NORMAL", "FUEGO", "AGUA", "ELEC", "PLANTA", "HIELO", "LUCHA", "VENENO", "TIERRA", "VUELO", "PSI", "BICHO", "ROCA", "FANT", "DRAGON", "SINIE", "ACERO", "HADA" },
    { "", "NORMAL", "FIRE", "WATER", "ELEC", "GRASS", "ICE", "FIGHT", "POISON", "GROUND", "FLY", "PSY", "BUG", "ROCK", "GHOST", "DRAGON", "DARK", "STEEL", "FAIRY" },
    { "", "NORMAL", "FEU", "EAU", "ELEC", "PLANTE", "GLACE", "COMBAT", "POISON", "SOL", "VOL", "PSY", "INSECT", "ROCHE", "SPECTRE", "DRAGON", "TENEBR", "ACIER", "FEE" },
    { "", "NORMAL", "FEUER", "WASSER", "ELEKTRO", "PFLANZE", "EIS", "KAMPF", "GIFT", "BODEN", "FLUG", "PSYCHO", "KAEFER", "GESTEIN", "GEIST", "DRACHE", "UNLICHT", "STAHL", "FEE" },
    { "", "NORMALE", "FUOCO", "ACQUA", "ELETTRO", "ERBA", "GHIACCIO", "LOTTA", "VELENO", "TERRA", "VOLANTE", "PSICO", "COLEOT", "ROCCIA", "SPETTRO", "DRAGO", "BUIO", "ACCIAIO", "FOLLETTO" },
    { "", "NORMAL", "FOGO", "AGUA", "ELETR", "PLANTA", "GELO", "LUTA", "VENENO", "TERRA", "VOO", "PSI", "INSETO", "PEDRA", "FANT", "DRAGAO", "SOMBRIO", "ACO", "FADA" },
    { "", "NORMALNY", "OGIEN", "WODA", "ELEKTR", "TRAWA", "LOD", "WALKA", "TRUJACY", "ZIEMIA", "LATAJACY", "PSYCH", "ROBAK", "SKALA", "DUCH", "SMOK", "MROK", "STAL", "BAJKOWY" },
  };
  static_assert(sizeof(TYPE_NAMES) / sizeof(TYPE_NAMES[0]) == LANG_COUNT, "TYPE_NAMES: one row per language");
  if (type < 19) return TYPE_NAMES[gLang][type];
  switch (type) {
    case TYPE_NORMAL: return "NORMAL";
    case TYPE_FIRE: return "FIRE";
    case TYPE_WATER: return "WATER";
    case TYPE_ELECTRIC: return "ELEC";
    case TYPE_GRASS: return "GRASS";
    case TYPE_ICE: return "ICE";
    case TYPE_FIGHTING: return "FIGHT";
    case TYPE_POISON: return "POISON";
    case TYPE_GROUND: return "GROUND";
    case TYPE_FLYING: return "FLY";
    case TYPE_PSYCHIC: return "PSY";
    case TYPE_BUG: return "BUG";
    case TYPE_ROCK: return "ROCK";
    case TYPE_GHOST: return "GHOST";
    case TYPE_DRAGON: return "DRAGON";
    case TYPE_DARK: return "DARK";
    case TYPE_STEEL: return "STEEL";
    case TYPE_FAIRY: return "FAIRY";
  }
  return "";
}

uint16_t battleTypeColor(uint8_t type) {
  switch (type) {
    case TYPE_FIRE: return 0xEA87;
    case TYPE_WATER: return 0x4C98;
    case TYPE_ELECTRIC: return 0xBCA1;
    case TYPE_GRASS: return 0x3C49;
    case TYPE_ICE: return 0x5D99;
    case TYPE_FIGHTING: return 0xA2A5;
    case TYPE_POISON: return 0x8A73;
    case TYPE_GROUND: return 0xB447;
    case TYPE_FLYING: return 0x8D7F;
    case TYPE_PSYCHIC: return 0xD28F;
    case TYPE_BUG: return 0x7CC4;
    case TYPE_ROCK: return 0x9407;
    case TYPE_GHOST: return 0x6B33;
    case TYPE_DRAGON: return 0x5A5F;
    case TYPE_DARK: return 0x5ACB;
    case TYPE_STEEL: return 0xA534;
    case TYPE_FAIRY: return 0xF3B7;
    default: return 0x8C4D;
  }
}

void typeText(char *buf, size_t len, const DexEntry &d) {
  if (d.type2 == TYPE_NONE) snprintf(buf, len, "%s", battleTypeName(d.type1));
  else snprintf(buf, len, "%s %s", battleTypeName(d.type1), battleTypeName(d.type2));
}

int typeChipWidth(uint8_t type) {
  return (int)strlen(battleTypeName(type)) * 6 + 14;
}

void drawTypeChip(int x, int y, uint8_t type) {
  if (type == TYPE_NONE) return;
  const char *label = battleTypeName(type);
  int w = typeChipWidth(type);
  gfx->fillRoundRect(x, y, w, 16, 5, lerp565(battleTypeColor(type), UI_WHITE, 5, 8));
  gfx->drawRoundRect(x, y, w, 16, 5, UI_INK);
  pen.setTextSize(1);
  pen.setTextColor(UI_INK);
  pen.setCursor(x + 7, y + 5);
  pen.print(label);
}

int drawTypeChips(int x, int y, const DexEntry &d, bool alignRight) {
  int w1 = typeChipWidth(d.type1);
  int w2 = d.type2 == TYPE_NONE ? 0 : typeChipWidth(d.type2);
  int total = w1 + (w2 ? 4 + w2 : 0);
  int sx = alignRight ? x - total : x;
  drawTypeChip(sx, y, d.type1);
  if (d.type2 != TYPE_NONE) drawTypeChip(sx + w1 + 4, y, d.type2);
  pen.setTextSize(2);
  return sx;
}

// Weaknesses ("x2", red) or resistances ("/2", green) of a species as chips on one row;
// stops when the row is full.
void drawMatchupRow(int y, const DexEntry &d, bool weak) {
  uint8_t list[BATTLE_MATCHUP_MAX];
  uint8_t count = battleMatchups(d.type1, d.type2, weak, list);
  const int mark = 22;  // width of the "x2" / "/2" marker
  int total = mark;
  uint8_t shown = 0;
  while (shown < count && total + 4 + typeChipWidth(list[shown]) <= 316) {
    total += 4 + typeChipWidth(list[shown]);
    shown++;
  }
  if (shown == 0) return;
  int x = CX - total / 2;
  pen.setTextSize(1);
  pen.setTextColor(weak ? UI_BAR_BAD : UI_BAR_OK);
  pen.setCursor(x, y + 5);
  pen.print(weak ? "x2" : "/2");
  x += mark;
  for (uint8_t i = 0; i < shown; i++) {
    x += 4;
    drawTypeChip(x, y, list[i]);
    x += typeChipWidth(list[i]);
  }
  pen.setTextSize(2);
}

void drawWildPrompt() {
  pocket::View v{gfx->getFramebuffer()};
  v.panel({59,77,348,273},28,pocket::ink);
  v.label(CX,102,307,21,T(S_WILD_Q),pocket::gold);
  balls::portrait(v,thumbs.get(wildPromptDex),CX,155,72);
  char name[44];
  snprintf(name,sizeof name,"%s%s  %s %u",wildPromptShiny?"*":"",dexName(wildPromptDex),
           gLang==LANG_PL?"Poz.":"Lv.",wildPromptLevel);
  v.label(CX,207,306,19,name);
  const Chain &row = adventure.chain();
  if (row.count > 1 && row.species == wildPromptDex) {
    char s[24];
    snprintf(s, sizeof s, "x%u", row.count + 1U);
    v.label(334,155,60,24,s,pocket::mint);
  }
  v.button({93,226,280,44},T(S_FIGHT),pocket::gold);
  v.button({93,278,280,44},T(S_LATER),pocket::ice);
  char cost[24];
  snprintf(cost,sizeof cost,"%s -%u",W(W_POWER_FOOD),(unsigned)Pet::WILD_BATTLE_ENERGY);
  v.label(CX,336,200,16,cost,pocket::ice);
}

void drawPetEvent() {
  uint32_t now = millis();
  if (petEventUntil && deadlineReached(now, petEventUntil)) petEventUntil = 0;
  if (!petEventUntil && (!petEventFeedbackUntil || deadlineReached(now, petEventFeedbackUntil))) return;

  int16_t ex = 365, ey = 209;
  if (petEventUntil) {
    gfx->fillCircle(ex, ey, 32, UI_WHITE);
    gfx->drawCircle(ex, ey, 34, UI_BAR_WARN);
    if (petEventType == PET_EVENT_BERRY) {
      drawMap(SPR_ICON_BERRY_G, 16, ex - 24, ey - 24, 3, false);
    } else if (petEventType == PET_EVENT_HEART) {
      drawMap(SPR_HEART, 32, ex - 32, ey - 32, 2, false);
    } else {
      pen.setTextColor(UI_BAR_WARN);
      pen.setTextSize(4);
      pen.setCursor(ex - 12, ey - 18);
      pen.print("*");
      gfx->fillCircle(ex - 14, ey + 12, 4, UI_WHITE);
      gfx->fillCircle(ex + 16, ey + 10, 4, UI_WHITE);
    }
  }
  if (petEventFeedbackUntil && deadlineActive(now, petEventFeedbackUntil)) {
    pen.setTextColor(UI_BAR_WARN);
    pen.setTextSize(2);
    pocket::View feedback{gfx->getFramebuffer()};
    const bool longText=strlen(petEventMsg)>17;  // cele i komunikaty z przygody
    feedback.panel(longText?pocket::Rect{63,222,340,36}:pocket::Rect{122,224,222,32},14,pocket::ink);
    feedback.label(CX,240,longText?326:210,longText?18:16,petEventMsg,pocket::gold);
  }
}

void drawPocketMon(PmdMon &m, int dex, int x, int y, int w, int h, uint8_t hat) {
  pocket::View view{gfx->getFramebuffer()};
  if (m.has(PMD_IDLE)) {
    const PmdAct &a=m.acts[PMD_IDLE];
    const uint8_t *frame=a.data+pmdFrameAt(a,millis(),true)*a.w*a.h;
    view.sprite(frame,m.pal,a.w,a.h,x,y,w,h,hat,battleOpen ? 136 : 78);
  } else {
    const uint8_t *th=thumbs.get(dex);
    if (th) drawThumb(th,x-48,y-96,3,false);
    else view.label(x,y-48,w,24,"?",pocket::ink);
  }
}

// One fighter in any battle. Species without an attack or hurt clip (built-in graphics hold only
// the standing one) still lunge, flinch and flash. East Blue art looks right, so a rival is mirrored.
void drawBattleMon(PmdMon &m, int dex, battle_anim::Side side, int x, int ground, int w, int h, uint8_t hat, int ceiling) {
  if (!m.has(PMD_IDLE)) {
    drawPocketMon(m,dex,x,ground,w,h,hat);
    return;
  }
  const uint32_t now=millis();
  const auto pose=battleAnim.pose(side,now);
  const bool mirror=side==battle_anim::Rival && eastPet(dex);
  const int cx=x+(side==battle_anim::Rival?-pose.dx:pose.dx);
  pocket::View view{gfx->getFramebuffer()};
  const PmdAct &idle=m.acts[PMD_IDLE];
  const uint8_t act=pose.clip==battle_anim::Strike?PMD_ATTACK:pose.clip==battle_anim::Flinch?PMD_HURT:PMD_IDLE;
  if (act!=PMD_IDLE && m.has(act)) {
    const PmdAct &a=m.acts[act];
    const uint8_t *frame=a.data+pmdFrameAt(a,pmdActTotalMs(a)*pose.at/1000,false)*a.w*a.h;
    view.clip(frame,m.pal,a.w,a.h,pocket::View::opaque(idle.data,idle.w,idle.h),cx,ground,w,h,hat,ceiling,mirror,pose.flash);
    return;
  }
  const uint8_t *frame=idle.data+pmdFrameAt(idle,now,true)*idle.w*idle.h;
  view.sprite(frame,m.pal,idle.w,idle.h,cx,ground,w,h,hat,ceiling,mirror,pose.flash);
}

// The one who strikes is drawn last, over the other.
void drawBattlePair(int foeDex) {
  using namespace battle_anim;
  const Side front=battleAnim.striker(millis());
  for (Side side : {front==Player?Rival:Player, front}) {
    if (side==Player) drawBattleMon(pmd,pet.speciesId,Player,127,249,110,pet.hat?85:98,pet.look(),136);
    else drawBattleMon(wildPmd,foeDex,Rival,339,249,110,98,HAT_NONE,136);
  }
}

void renderBattle() {
  if (battleResolved) battleDirty = battleAnim.active(millis());  // let the last blow finish
  pocket::View view{gfx->getFramebuffer()};
  if (catchRing.active) {
    uint32_t frameTime=millis();
    catchui::draw(view,catchRing,frameTime,dexName(battleDex));
    drawPocketMon(wildPmd,battleDex,CX,259,80,78,HAT_NONE);
    flushStampedFrame();
    bool inside=catchRing.inside(catchRing.radiusAt(frameTime));
    if (inside && !catchRing.shownInside) sfxPlay(SFX_EVENT_SPARKLE);
    catchRing.shownInside=inside;
    return;
  }
  if (battleKeepPending) {
    view.scene(false);
    char title[32];
    snprintf(title,sizeof title,"%s%s",battleShiny?"*":"",dexName(battleDex));
    // stworek jest juz zapisany: ekran pokazuje, dokad trafil, i miejsca sprzed zlapania
    const int freeSlots=battleBoxed || petTeam.journalPending()?0:TEAM_SIZE-petTeam.count()+(battleKept?1:0);
    view.caughtControls(title,freeSlots,battleBoxed || (pokebox.writable() && !pokebox.full()),battleStoreFailed);
    drawPocketMon(wildPmd,battleDex,CX,243,162,124,false);
    flushStampedFrame();
    return;
  }
  {
    view.scene(true);
    char types[36],foe[28];
    typeText(types,sizeof types,DEX_TBL[pet.speciesId]);
    view.fighter(133,pet.nick[0]?pet.nick:dexName(pet.speciesId),battlePlayer.level,
                 battleRun.playerHp,battleRun.playerMaxHp,types,false);
    typeText(types,sizeof types,DEX_TBL[battleDex]);
    snprintf(foe,sizeof foe,"%s%s",battleShiny?"*":"",dexName(battleDex));
    view.fighter(333,foe,battleLevel,battleRun.enemyHp,battleRun.enemyMaxHp,types,pet.isCaught(battleDex));
    drawBattlePair(battleDex);
    if(!battleResolved) {
      view.battleControls(battleRun,battlePlainMoves,
        battleTypeName(battleTypeMove(battleRun.player,0)),battleTypeName(battleTypeMove(battleRun.player,1)),
        battleMsg,battleTurn.enemyDamage);
    } else {
      view.label(CX,43,243,25,battleTurn.playerWon?T(S_WIN):T(S_LOSS),pocket::ink);
      char rounds[36],damage[48],reward[72]={};
      if(battleCatchOffered && !battleCatchDone) snprintf(rounds,sizeof rounds,W(W_THROW_COST_FMT),(unsigned)Pet::CATCH_ENERGY);
      else snprintf(rounds,sizeof rounds,T(S_ROUNDS_FMT),battleRun.round);
      snprintf(damage,sizeof damage,T(S_DAMAGE_FMT),battleRun.playerDamageTotal,battleRun.enemyDamageTotal);
      view.label(CX,302,330,19,rounds,pocket::ice);
      const char *line=damage,*message=reward;
      if(battleCatchDone && battleCatchTried) {
        message=battleCatchSuccess?T(S_CAUGHT_OK):T(S_ESCAPED);
        if(battleCatchSuccess) line=battleKept?T(S_KEPT):battleBoxed?T(S_PBX_STOWED):pocket::caption(pocket::Record);
      } else if(battleTurn.playerWon) battleRewardText(reward,sizeof reward);
      else if(battleRespectCatch && battleCatchOffered && !battleCatchDone) message=T(S_CLOSE_CHANCE);
      if(leagueFight>=0) message=!battleTurn.playerWon?"":!leagueFirstWin?W(W_HAVE_BADGE):leagueFight==league::FINAL?W(W_CHAMPION):W(W_BADGE_WON);
      if(battleLoot!=BAG_COUNT && !battleCatchDone) {
        const size_t used=strlen(reward);
        if(message==reward) snprintf(reward+used,sizeof reward-used,"%s+ %s",used?"  ":"",advui::itemName(battleLoot));
      }
      if(battleCatchOffered && !battleCatchDone && (adventure.items(BAG_GOOD_BALL) || adventure.items(BAG_GREAT_BALL))) {
        char ball[40];
        if(battleBall==BAG_COUNT) snprintf(ball,sizeof ball,"%s  >",W(W_BASIC_BALL));
        else snprintf(ball,sizeof ball,"%s x%u  >",advui::itemName((BagItem)battleBall),adventure.items((BagItem)battleBall));
        view.button(ballChoice,ball,battleBall==BAG_COUNT?pocket::cream:pocket::mint,18);
      } else view.label(CX,335,342,18,line);
      view.label(CX,365,301,19,message,pocket::gold);
      if(battleCatchOffered && !battleCatchDone) {
        view.button(pages::catchNow,gLang==LANG_PL?"ZŁAP":T(S_CATCH_WILD),pocket::gold);
        view.button(pages::leave,T(S_LEAVE_WILD),pocket::ice);
      } else view.button(pages::closeResult,T(S_OK),pocket::mint);
    }
  }
  flushStampedFrame();
}

// ---------- ficha del bicho (deslizar vertical) ----------

void drawCardStat(int y,const char *label,uint16_t val,uint16_t maxBar,uint16_t color) {
  pocket::View v{gfx->getFramebuffer()};
  char num[10];
  snprintf(num,sizeof num,"%u",val);
  v.label(103,y+8,102,18,label,pocket::ink);
  v.meter(238,y+4,151,val,maxBar,color);
  v.label(355,y+8,64,20,num,pocket::ink);
}

void openClock() {
  deviceDetails=false;
  copyPage=-1;
  uint32_t e = pet.lastSeenEpoch ? pet.lastSeenEpoch : rtcEpoch();
  clockH = (e / 3600) % 24;
  clockM = (e / 60) % 60;
  clockOpen = true;
  clockDirty = true;
  lockTouchBrief();
  sfxPlay(SFX_MENU);
}

void applyClock() {
  uint32_t base = pet.lastSeenEpoch ? pet.lastSeenEpoch : rtcEpoch();
  uint32_t e = nearestTimeOfDay(base, clockH, clockM);
  rtcSetEpoch(e);
  pet.setClock(e);
  clockOpen = false;
  markUiDirty();
  lockTouchBrief();
}

#define LANG_PILL_Y 264
#define LANG_PILL_H 49
#define LANG_PILL_X 332
#define LANG_PILL_W 84
#define SOUND_PILL_X 50
#define SOUND_PILL_W 125
#define PSAVE_PILL_X 183
#define PSAVE_PILL_W 141

const char *soundModeLabel() {
  switch (audioMode()) {
    case SOUND_FULL: return T(S_SND_FULL);
    case SOUND_MED: return T(S_SND_MED);
    case SOUND_LOW: return T(S_SND_LOW);
    default: return T(S_SND_OFF);
  }
}

uint8_t nextSoundMode() {
  switch (audioMode()) {
    case SOUND_FULL: return SOUND_MED;
    case SOUND_MED: return SOUND_LOW;
    case SOUND_LOW: return SOUND_OFF;
    default: return SOUND_FULL;
  }
}
static const char *const LANG_CODES[] = { "ES", "EN", "FR", "DE", "IT", "PT", "PL" };
static_assert(sizeof(LANG_CODES) / sizeof(LANG_CODES[0]) == LANG_COUNT, "LANG_CODES: one row per language");

const char *powerSaveLabel() {
  return powerSave ? T(S_PSAVE_ON) : T(S_PSAVE_OFF);
}

void drawStatusLine(int y, const char *label, const char *value, uint16_t valueColor) {
  pocket::View v{gfx->getFramebuffer()};
  v.panel({66,y,334,43},13,pocket::cream);
  v.label(123,y+21,95,17,label,pocket::track);
  v.label(277,y+21,196,18,value,valueColor==UI_BAR_OK?0x03c9:valueColor==UI_BAR_WARN?0x9900:pocket::ink);
}

static const char *const HELP_WORD[] = { "AYUDA", "HELP", "AIDE", "HILFE", "AIUTO", "AJUDA", "POMOC" };
static_assert(sizeof(HELP_WORD) / sizeof(HELP_WORD[0]) == LANG_COUNT, "HELP_WORD: one row per language");
static const char *const HELP_TITLES[][HELP_PAGE_COUNT] = {
  { "CUIDADO", "SUENO/ENERGIA", "MINIJUEGOS", "COMBATE 1", "COMBATE 2", "COLECCION", "EXTRAS", "EXPEDICION" },
  { "CARE", "SLEEP/ENERGY", "MINIGAMES", "BATTLE 1", "BATTLE 2", "COLLECTION", "EXTRAS", "EXPEDITION" },
  { "SOIN", "SOMMEIL/ENE", "MINI-JEUX", "COMBAT 1", "COMBAT 2", "COLLECTION", "EXTRAS", "EXPEDITION" },
  { "PFLEGE", "SCHLAF/ENERGIE", "MINISPIELE", "KAMPF 1", "KAMPF 2", "SAMMLUNG", "EXTRAS", "EXPEDITION" },
  { "CURA", "SONNO/ENERGIA", "MINIGIOCHI", "LOTTA 1", "LOTTA 2", "COLLEZIONE", "EXTRA", "SPEDIZIONE" },
  { "CUIDADO", "SONO/ENERGIA", "MINIJOGOS", "BATALHA 1", "BATALHA 2", "COLECAO", "EXTRAS", "EXPEDICAO" },
  { "Opieka", "Sen i energia", "Zabawy", "Walka", "Łapanie", "Kolekcja", "Drużyna", "Wyprawa" },
};
static_assert(sizeof(HELP_TITLES) / sizeof(HELP_TITLES[0]) == LANG_COUNT, "HELP_TITLES: one row per language");

static const char *const HELP_LINES[][HELP_PAGE_COUNT][HELP_LINE_COUNT] = {
  {
    { "Comida baja = descuido.", "Jugar sube alegria.", "Bano limpia suciedad.", "Tocar da alegria/vinc.", "Peso alto te frena.", "Dulce alegra, engorda." },
    { "Dormir recupera energia.", "Durmiendo todo baja lento.", "Luz despierta o duerme.", "PWR corto apaga pantalla.", "Ahorro usa light sleep.", "Sin borrar conserva save." },
    { "Bola: toca la bola.", "Atrapa: toca iconos.", "Memo: repite secuencia.", "Limpia: toca manchas.", "Tipo: elige ventaja.", "Dan records y entreno." },
    { "Rapido: menos dano.", "Rival esquiva poco.", "Recibes algo menos dano.", "Fuerte: mas dano.", "Riesgo y contra mayor.", "No siempre conviene." },
    { "Esquivar evita dano.", "Si sale: Contra listo.", "Prox ataque pega mas.", "Ruhe/Descanso cura 2x.", "Tambien da Guardia.", "Tipos suben/bajan dano." },
    { "Pokedex: desliza lado.", "Criado y atrapado cuentan.", "10/25/50/100/151/160/200/251/300/386: marcos.", "Perfil: elige marco.", "Detalle conocido: chirp.", "SON TODO: toca pet." },
    { "Diario da metas diarias.", "Eventos salen raros.", "Batallas salvajes opc.", "Captura tras ganar.", "Rachas y medallas quedan.", "Agita: juega. Paseo da FEL." },
    { "Expedicion: 15/30/60 min.", "Cuesta energia al salir.", "El bicho sigue disponible.", "Buen cuidado mejora premio.", "Recoge 1 objeto al volver.", "Chip abre esta tarjeta." },
  },
  {
    { "Low food = slip-up.", "Play raises joy.", "Bath cleans dirt.", "Petting gives joy/bond.", "High weight slows you.", "Candy cheers but fattens." },
    { "Sleep restores energy.", "Needs decay slower asleep.", "Light toggles sleep.", "Short PWR screen off.", "Power Save light-sleeps.", "No erase keeps saves." },
    { "Run: tap to jump.", "Tilt to catch berries.", "Move the shield around.", "Clean: tap stains.", "Type: pick advantage.", "Records and training." },
    { "Quick: lower damage.", "Enemy dodges less.", "You take less damage.", "Heavy: more damage.", "More risk/counterplay.", "Not always best." },
    { "Dodge avoids damage.", "Success: Counter ready.", "Next attack hits harder.", "Rest heals only 2x.", "Rest also gives Guard.", "Types change damage." },
    { "Pokedex: side swipe.", "Raised and caught count.", "10/25/50/100/151/160/200/251/300/386: frames.", "Profile: choose frame.", "Known detail: species chirp.", "SND ALL: tap pet." },
    { "Daily gives small goals.", "Events appear rarely.", "Wild battles are optional.", "Catch after winning.", "Streaks/medals persist.", "Shake to play. Walk gives JOY." },
    { "Expedition: 15/30/60 min.", "Energy is spent at start.", "Pet stays available.", "Care and bond improve finds.", "Claim 1 item when back.", "Chip opens this card." },
  },
  {
    { "Faim basse = erreur.", "Jouer monte la joie.", "Bain nettoie.", "Caresse donne lien/joie.", "Poids haut ralentit.", "Bonbon rend gros." },
    { "Sommeil rend energie.", "Besoins baissent moins.", "Lumiere dort/reveille.", "PWR court eteint ecran.", "Eco utilise light sleep.", "Sans erase garde save." },
    { "Balle: touche la balle.", "Attrape: touche icones.", "Memo: repete sequence.", "Nettoie: touche taches.", "Type: choisis avantage.", "Records et entrainement." },
    { "Rapide: degats bas.", "Ennemi esquive moins.", "Tu subis moins.", "Fort: degats hauts.", "Risque plus grand.", "Pas toujours meilleur." },
    { "Esquive evite degats.", "Succes: Contre pret.", "Prochaine attaque plus.", "Repos soigne 2 fois.", "Repos donne Garde.", "Types changent degats." },
    { "Pokedex: glisse cote.", "Eleve et capture comptent.", "10/25/50/100/151/160/200/251/300/386: cadres.", "Profil: choisis cadre.", "Detail connu: chirp.", "SON TOUT: touche pet." },
    { "Quotidien donne buts.", "Events rares.", "Combats sauvages option.", "Capture apres victoire.", "Series/medailles restent.", "Secoue: joue. Marche = JOIE." },
    { "Expedition: 15/30/60 min.", "Energie payee au depart.", "Le pet reste disponible.", "Soin/lien aide le butin.", "Prends 1 objet au retour.", "Chip ouvre cette carte." },
  },
  {
    { "Food 0 = Patzer.", "Spielen hebt Freude.", "Bad reinigt Hygiene.", "Streicheln gibt Bond.", "Hohes Gewicht bremst.", "Candy freut, macht dick." },
    { "Schlaf gibt Energie.", "Needs sinken langsamer.", "Licht: schlafen/wach.", "PWR kurz: Screen aus.", "Sparen nutzt Light Sleep.", "Ohne Erase bleibt Save." },
    { "Ball: Ball antippen.", "Fangen: Icons treffen.", "Memo: Folge merken.", "Putzen: Flecken tippen.", "Typ: Vorteil waehlen.", "Gibt Rekorde/Training." },
    { "Schnell: weniger Schaden.", "Gegner weicht selten aus.", "Du kassierst weniger.", "Stark: mehr Schaden.", "Mehr Risiko/Gegendruck.", "Nicht immer beste Wahl." },
    { "Ausweichen meidet Schaden.", "Klappt es: Konter bereit.", "Naechster Angriff staerker.", "Ruhen heilt nur 2x.", "Ruhen gibt auch Schutz.", "Typen aendern Schaden." },
    { "Pokedex: seitlich wischen.", "Aufz./gefangen zaehlen.", "10/25/50/100/151/160/200/251/300/386: Rahmen.", "Profil: Rahmen waehlen.", "Bekanntes Detail: Chirp.", "TON VIEL: Pet tippen." },
    { "Taeglich gibt Ziele.", "Events sind selten.", "Wildkampf ist optional.", "Fangen nach Sieg.", "Serien/Medaillen bleiben.", "Schuetteln spielt. Gehen = JOY." },
    { "Expedition: 15/30/60 Min.", "Kostet beim Start Energie.", "Pet bleibt verfuegbar.", "Pflege/Bond verbessert Fund.", "Fund danach einsammeln.", "Chip oeffnet diese Karte." },
  },
  {
    { "Cibo 0 = errore.", "Gioca aumenta gioia.", "Bagno pulisce.", "Carezza da legame.", "Peso alto rallenta.", "Dolce rallegra, ingrassa." },
    { "Sonno da energia.", "Bisogni calano meno.", "Luce dorme/sveglia.", "PWR corto spegne schermo.", "Risparmio usa light sleep.", "Senza erase salva." },
    { "Palla: tocca palla.", "Prendi: tocca icone.", "Memo: ripeti sequenza.", "Pulisci: tocca macchie.", "Tipo: scegli vantaggio.", "Record e allenamento." },
    { "Rapido: meno danni.", "Nemico schiva meno.", "Subisci meno danni.", "Forte: piu danni.", "Piu rischio.", "Non sempre migliore." },
    { "Schiva evita danni.", "Successo: contro pronto.", "Prox attacco piu forte.", "Riposo cura solo 2x.", "Riposo da Guardia.", "Tipi cambiano danni." },
    { "Pokedex: scorri lato.", "Allevato e preso contano.", "10/25/50/100/151/160/200/251/300/386: cornici.", "Profilo: scegli cornice.", "Dettaglio noto: chirp.", "SON TUTTO: tocca pet." },
    { "Quotidiano da obiettivi.", "Eventi rari.", "Lotte selvatiche opz.", "Cattura dopo vittoria.", "Serie/medaglie restano.", "Scuoti: gioca. Cammina = GIO." },
    { "Spedizione: 15/30/60 min.", "Energia spesa alla partenza.", "Il pet resta disponibile.", "Cura/legame migliora premio.", "Ritira 1 oggetto al ritorno.", "Chip apre questa carta." },
  },
  {
    { "Comida 0 = falha.", "Jogar sobe alegria.", "Banho limpa.", "Carinho da vinculo.", "Peso alto atrasa.", "Doce alegra, engorda." },
    { "Sono da energia.", "Necessidades caem menos.", "Luz dorme/acorda.", "PWR curto apaga tela.", "Poupanca usa light sleep.", "Sem erase guarda save." },
    { "Bola: toque na bola.", "Pegar: toque icones.", "Memo: repita sequencia.", "Limpa: toque manchas.", "Tipo: escolha vantagem.", "Recordes e treino." },
    { "Rapido: dano menor.", "Rival desvia menos.", "Voce recebe menos.", "Forte: dano maior.", "Mais risco.", "Nem sempre melhor." },
    { "Desviar evita dano.", "Sucesso: contra pronto.", "Prox ataque mais forte.", "Descanso cura so 2x.", "Descanso da Guarda.", "Tipos mudam dano." },
    { "Pokedex: deslize lado.", "Criado e apanhado contam.", "10/25/50/100/151/160/200/251/300/386: molduras.", "Perfil: escolha moldura.", "Detalhe conhecido: chirp.", "SOM TODO: toque pet." },
    { "Diario da metas.", "Eventos sao raros.", "Batalha selvagem opc.", "Captura apos vitoria.", "Series/medalhas ficam.", "Agita: joga. Andar da ALE." },
    { "Expedicao: 15/30/60 min.", "Energia gasta ao sair.", "Pet fica disponivel.", "Cuidado/laco melhora premio.", "Recolhe 1 item ao voltar.", "Chip abre este cartao." },
  },
  {
    { "Spójrz na cztery paski.", "Głód? Naciśnij Karm.", "Wybierz owoc.", "Smutno? Pobawcie się!", "Brud? Naciśnij Myj.", "Pogłaszcz przyjaciela." },
    { "Mało energii?", "Naciśnij Śpij.", "Daj stworkowi odpocząć.", "Sen dodaje energii.", "Żeby znów się bawić,", "naciśnij Obudź." },
    { "Naciśnij Baw się.", "Bieg: dotknij, by skoczyć.", "Jagody: przechylaj ekran.", "Broń jajka tarczą.", "Sprzątaj, dotykając plam.", "Wybierz silniejszy żywioł." },
    { "Naciśnij Walka.", "Sprawdź żywioł rywala.", "Szukaj napisu Silny.", "Dotknij wybranego ataku.", "Unik pomaga się obronić.", "Odpoczynek przywraca siły." },
    { "Po walce wybierz ZŁAP.", "Kółko rośnie i maleje.", "Masz cztery sekundy.", "Patrz na jasny pas.", "Gdy zobaczysz TERAZ!", "dotknij raz w dowolnym miejscu." },
    { "Otwórz Pudełko.", "Z drużyny: wybierz kulkę.", "Naciśnij Do pudełka.", "Dotknij stworka w pudełku.", "Naciśnij Do drużyny.", "Gatunki pokazują zdobycze." },
    { "Po złapaniu wybierz drużynę.", "Otwórz Drużynę w domu.", "Dotknij kulki ze stworkiem.", "Sprawdź, kto się pokazał.", "Naciśnij Wybieram.", "Wypuść oddaje go na zawsze." },
    { "W profilu znajdź Wyprawę.", "Wybierz miejsce i czas.", "Sprawdź koszt energii.", "Spacer daje dodatkową szansę.", "Po powrocie odbierz skarb.", "Znajdziesz go w plecaku." },
  },
};
static_assert(sizeof(HELP_LINES) / sizeof(HELP_LINES[0]) == LANG_COUNT, "HELP_LINES: one row per language");

void renderHelp() {
  helpDirty=false;
  if(helpPage>=HELP_PAGE_COUNT) helpPage=0;
  pocket::View v{gfx->getFramebuffer()};
  pages::helpPage(v,HELP_TITLES[gLang][helpPage],HELP_LINES[gLang][helpPage],helpPage,HELP_PAGE_COUNT);
  flushStampedFrame();
}

void openHelp() {
  helpPage = 0;
  helpOpen = true;
  clockOpen = false;
  helpDirty = true;
  lockTouchBrief();
  sfxPlay(SFX_MENU);
}

void helpTap(int16_t x, int16_t y) {
  if(pages::back.hit(x,y)) {
    helpOpen=false;
    clockOpen=true;
    clockDirty=true;
    lockTouchBrief();
    sfxPlay(SFX_TAP);
  } else if(pages::left.hit(x,y) || (y<396 && x<CX)) onSwipe(1);
  else if(pages::right.hit(x,y) || (y<396 && x>CX)) onSwipe(-1);
}

constexpr pocket::Rect COPIES_BUTTON{66,202,334,43};

void renderClock() {
  clockDirty=false;
  pocket::View v{gfx->getFramebuffer()};
  bool pl=gLang==LANG_PL;
  if(copyPage>=0) {
    if(copyPage) card_copies::detail(v,backupCard.copy(copyPage-1),rtcEpoch(),releaseHold.percent(millis()),copyNote);
    else card_copies::list(v,backupCard,rtcEpoch(),copyNote);
    flushStampedFrame();
    return;
  }
  v.scene(false,true);
  pages::heading(v,deviceDetails?(pl?"Urządzenie":"Info"):T(S_SET_TIME));
  if(!deviceDetails) {
    char t[10];
    snprintf(t,sizeof t,"%02d:%02d",clockH,clockM);
    v.label(CX,119,256,57,t,pocket::gold);
    v.label(166,165,120,18,T(S_HOUR));
    v.label(314,165,120,18,T(S_MIN));
    for(int i=0;i<4;i++) v.button({104+i*66+(i>=2?16:0),190,58,56},i%2?"+":"-",pocket::cream,27);
    v.button({SOUND_PILL_X,LANG_PILL_Y,SOUND_PILL_W,LANG_PILL_H},soundModeLabel(),audioMode()?pocket::mint:pocket::cream,17);
    v.button({PSAVE_PILL_X,LANG_PILL_Y,PSAVE_PILL_W,LANG_PILL_H},powerSaveLabel(),powerSave?pocket::gold:pocket::cream,17);
    v.button({LANG_PILL_X,LANG_PILL_Y,LANG_PILL_W,LANG_PILL_H},LANG_CODES[gLang],pocket::ice);
    v.button(pages::details,pl?"O urządzeniu":"Info",pocket::ice);
    v.button(pages::help,pl?"Pomoc":HELP_WORD[gLang],pocket::cream,17);
    v.button(pages::save,T(S_OK),pocket::mint);
    flushStampedFrame();
    return;
  }
  char fwLine[34];
  snprintf(fwLine, sizeof(fwLine), "v%s", FW_VERSION);
  drawStatusLine(96, "FW", fwLine, UI_INK);
  drawStatusLine(149, "SAVE", pet.saveLoadedFromNvs ? T(S_OK) : T(S_STATUS_NEW), pet.saveLoadedFromNvs ? UI_BAR_OK : UI_BAR_WARN);
  if (sdReady) v.button(COPIES_BUTTON, T(S_COPY_TITLE), pocket::gold);
  else drawStatusLine(202, "SD", "NO", UI_BAR_WARN);
  drawStatusLine(255, "SPR", (pmd.loaded || mon.loaded) ? T(S_OK) : T(S_STATUS_FLASH_NO), (pmd.loaded || mon.loaded) ? UI_BAR_OK : UI_BAR_WARN);
  char petLine[32];
  if (pet.isEgg()) snprintf(petLine, sizeof(petLine), "%s", T(S_EGG_HDR));
  else {
    char level[12];
    snprintf(level, sizeof(level), T(S_LEVEL_SHORT_FMT), pet.level());
    snprintf(petLine, sizeof(petLine), "#%d %s", pet.speciesId, level);
  }
  drawStatusLine(308, "PET", petLine, UI_INK);

  pages::nav(v,false,false);
  flushStampedFrame();
}

void clockTap(int16_t x, int16_t y) {
  if (copyPage >= 0) { copiesTap(x, y); return; }
  if (deviceDetails && sdReady && COPIES_BUTTON.hit(x, y)) {
    openCopies();
    clockDirty = true;
    lockTouchBrief();
    sfxPlay(SFX_MENU);
    return;
  }
  if(deviceDetails || pages::details.hit(x,y)) {
    if(!deviceDetails || pages::back.hit(x,y)) {
      deviceDetails=!deviceDetails;
      clockDirty=true;
      lockTouchBrief();
      sfxPlay(SFX_MENU);
    }
    return;
  }
  if (y >= 190 && y <= 248) {  // fila de botones +/-
    if (x >= 104 && x < 162) clockH = (clockH + 23) % 24;
    else if (x >= 170 && x < 228) clockH = (clockH + 1) % 24;
    else if (x >= 252 && x < 310) clockM = (clockM + 59) % 60;
    else if (x >= 318 && x < 376) clockM = (clockM + 1) % 60;
    clockDirty = true;
    return;
  }
  if (y >= LANG_PILL_Y && y <= LANG_PILL_Y + LANG_PILL_H) {
    if (x >= SOUND_PILL_X && x < SOUND_PILL_X + SOUND_PILL_W) {
      audioSetMode(nextSoundMode());
      clockDirty = true;
      if (audioEnabled()) sfxPlay(SFX_LEVEL);  // confirma el nuevo modo si no esta apagado
      return;
    }
    if (x >= PSAVE_PILL_X && x < PSAVE_PILL_X + PSAVE_PILL_W) {
      setPowerSave(!powerSave);
      clockDirty = true;
      sfxPlay(powerSave ? SFX_MENU : SFX_TAP);
      return;
    }
    if (x >= LANG_PILL_X && x < LANG_PILL_X + LANG_PILL_W) {  // cicla idioma
      setLang((Lang)((gLang + 1) % LANG_COUNT));
      clockDirty = true;
      sfxPlay(SFX_TAP);
      return;
    }
  }
  if (pages::help.hit(x,y)) { openHelp(); return; }
  if (pages::save.hit(x,y)) { applyClock(); return; }
}

// llama + numero de racha arriba a la izquierda
void drawStreakBadge() {
  if (pet.streak < 1) return;
  int x = 26, y = 16;
  gfx->fillTriangle(x + 8, y, x + 1, y + 17, x + 15, y + 17, UI_BAR_BAD);
  gfx->fillTriangle(x + 8, y + 7, x + 4, y + 17, x + 12, y + 17, UI_BAR_WARN);
  char s[6];
  snprintf(s, sizeof(s), "%u", pet.streak);
  pen.setTextColor(inkColor());
  pen.setTextSize(2);
  pen.setCursor(x + 22, y + 2);
  pen.print(s);
}

// banner temporal: medalla nueva o hito de racha
void drawCelebration() {
  const char *l1 = nullptr, *l2 = nullptr;
  char buf[20];
  if (pet.showMedal()) {
    for (int i = 0; i < MED_COUNT; i++)
      if (pet.newMedal & (1 << i)) { l2 = medalName(i); break; }
    l1 = T(S_MEDAL_BANNER);
  } else if (pet.showDexReward()) {
    l1 = T(S_NEW_FRAME);
    l2 = T((StrId)(S_RANK_TRAINER + pet.collectionRank()));
  } else if (pet.showMilestone()) {
    snprintf(buf, sizeof(buf), T(S_STREAK_DAYS_FMT), pet.streak);
    l1 = T(S_GREAT);
    l2 = buf;
  } else if (pet.showStepReward()) {
    l1 = T(S_STEP_REWARD);
    if (pet.lastStepReward() == STEP_REWARD_TRAIL_RANK) {
      snprintf(buf, sizeof(buf), T(S_TRAIL_RANK_FMT), pet.stepTrailRank());
      l2 = buf;
    } else if (pet.lastStepReward() == STEP_REWARD_ENERGY) {
      l2 = T(S_ITEM_ENERGY);
    } else if (pet.lastStepReward() == STEP_REWARD_TRAIN) {
      l2 = T(S_ITEM_TRAIN);
    } else {
      l2 = T(S_ITEM_SNACK);
    }
  }
  if (!l1) return;
  gfx->fillRoundRect(73, 150, 320, 96, 16, UI_BAR_WARN);
  gfx->drawRoundRect(73, 150, 320, 96, 16, UI_INK);
  pen.setTextColor(UI_INK);
  pen.setTextSize(3);
  pen.setCursor(CX - strlen(l1) * 9, 176);
  pen.print(l1);
  pen.setTextSize(2);
  pen.setCursor(CX - strlen(l2) * 6, 212);
  pen.print(l2);
}

uint16_t collectionFrameColor(uint8_t frame) {
  static const uint16_t COLORS[] = {
    UI_TRACK, UI_BAR_WARN, UI_BAR_OK, 0x4C98, UI_BAR_BAD, 0xF3B7, 0x7B5C,
    0x7BEF, 0xD452, 0xFD20, 0x051D,
  };
  return COLORS[frame < sizeof(COLORS) / sizeof(COLORS[0]) ? frame : 0];
}

static void drawFrameCorner(int x, int y, int sx, int sy, uint16_t color, uint8_t len) {
  gfx->drawLine(x, y, x + sx * len, y, color);
  gfx->drawLine(x, y, x, y + sy * len, color);
}

void drawCollectionFrame(uint8_t frame) {
  // Rahmen liegen hinter dem Portrait: Der Sprite bleibt voll sichtbar und
  // die frueheren ueberlagernden Kreise koennen nicht wieder auftauchen.
  if (frame >= pet.unlockedCollectionFrameCount()) frame = 0;
  const int left = 108, right = 358, top = 94, bottom = 302;
  uint16_t color = collectionFrameColor(frame);
  uint8_t len = 22 + frame * 3;
  drawFrameCorner(left, top, 1, 1, color, len);
  drawFrameCorner(right, top, -1, 1, color, len);
  drawFrameCorner(left, bottom, 1, -1, color, len);
  drawFrameCorner(right, bottom, -1, -1, color, len);

  if (frame >= 1) {
    uint16_t accent = frame == 4 ? UI_BAR_WARN : color;
    gfx->fillCircle(left + len + 7, top, 3, accent);
    gfx->fillCircle(right - len - 7, top, 3, accent);
    gfx->fillCircle(left + len + 7, bottom, 3, accent);
    gfx->fillCircle(right - len - 7, bottom, 3, accent);
  }
  if (frame >= 2) {
    uint8_t inner = len - 6;
    drawFrameCorner(left + 6, top + 6, 1, 1, color, inner);
    drawFrameCorner(right - 6, top + 6, -1, 1, color, inner);
    drawFrameCorner(left + 6, bottom - 6, 1, -1, color, inner);
    drawFrameCorner(right - 6, bottom - 6, -1, -1, color, inner);
  }
  if (frame >= 3) {
    gfx->fillRect(CX - 3, top - 3, 6, 6, color);
    gfx->fillRect(CX - 3, bottom - 3, 6, 6, color);
  }
  if (frame >= 4) {
    gfx->drawLine(left + 2, top + len + 10, left + 10, top + len + 2, UI_BAR_WARN);
    gfx->drawLine(right - 2, top + len + 10, right - 10, top + len + 2, UI_BAR_WARN);
    gfx->drawLine(left + 2, bottom - len - 10, left + 10, bottom - len - 2, UI_BAR_WARN);
    gfx->drawLine(right - 2, bottom - len - 10, right - 10, bottom - len - 2, UI_BAR_WARN);
  }
  if (frame >= 5) {
    gfx->fillCircle(CX, top - 12, 3, UI_BAR_WARN);
    gfx->fillCircle(CX, bottom + 12, 3, UI_BAR_WARN);
    gfx->fillCircle(left - 12, CY, 3, UI_BAR_WARN);
    gfx->fillCircle(right + 12, CY, 3, UI_BAR_WARN);
  }
}

// medallas en la ficha: badge con etiqueta, color si conseguida
void drawMedalBadge(int x, int y, int i) {
  bool got = pet.hasMedal(1 << i);
  gfx->fillRoundRect(x, y, 100, 24, 6, got ? UI_BAR_OK : UI_TRACK);
  if (!got) gfx->drawRoundRect(x, y, 100, 24, 6, UI_TRACK);
  pen.setTextColor(got ? UI_BG_DAY : 0x9492);
  pen.setTextSize(2);
  pen.setCursor(x + (100 - (int)strlen(medalLabel(i)) * 12) / 2, y + 5);
  pen.print(medalLabel(i));
}

// pagina 0: perfil (retrato grande, identidad, racha, vinculo, baya)
void renderCardProfile() {
  const char *nm = pet.nick[0] ? pet.nick : dexName(pet.speciesId);
  char head[26];
  snprintf(head, sizeof(head), T(S_NAME_FMT), pet.shiny ? "*" : "", nm, pet.level());
  pocket::View header{gfx->getFramebuffer()};
  pages::heading(header,head);
  if(pet.nick[0]) header.label(CX,84,252,16,dexName(pet.speciesId),pocket::ink);

  drawCollectionFrame(pet.collectionFrame);
  drawPocketMon(pmd,pet.speciesId,CX,206,125,pet.hat?89:114,pet.look());
  pocket::View view{gfx->getFramebuffer()};
  wardrobe::profileButton(view,pet.hat);

  // racha con llama
  char rl[40];
  snprintf(rl,sizeof rl,T(S_STREAK_FMT),pet.streak,pet.bestStreak);
  view.label(CX,226,220,17,rl,pocket::ink);
  view.meter(CX,263,168,pet.bond,100,0xd28f);
  view.label(108,267,75,17,gLang==LANG_PL?"Więź":T(S_VIN),pocket::ink);
  char bond[8];
  snprintf(bond,sizeof bond,"%u",pet.bond);
  view.label(351,267,57,18,bond,pocket::ink);

  const char *berry = !pet.berryKnown ? T(S_BERRY_UNK)
                      : pet.lovesBerry(0) ? T(S_BERRY_RED)
                      : pet.lovesBerry(1) ? T(S_BERRY_BLUE)
                                          : T(S_BERRY_GREEN);
  char info[40];
  snprintf(info, sizeof(info), T(S_INFO_FMT), berry,
           (unsigned long)(pet.ageMinutes / 1440));
  view.label(CX,288,350,16,info,pocket::ink);
  if(!pet.isEgg()) {
    view.button(balls::releaseActive,pet.favorite?"":gLang==LANG_PL?"Wypuść":T(S_RELEASE_BTN),pocket::ice);
    if(pet.favorite) balls::heart(view,balls::releaseActive.cx(),balls::releaseActive.cy()-2,20,balls::heartRed);
  }
  char known[56],frame[32],count[28];
  snprintf(count,sizeof count,T(S_KNOWN_FMT),pet.knownDexCount(),DEX_COUNT);
  snprintf(known,sizeof known,"%s   %s",T((StrId)(S_RANK_TRAINER+pet.collectionRank())),count);
  snprintf(frame,sizeof frame,T(S_FRAME_FMT),pet.collectionFrame+1,pet.unlockedCollectionFrameCount());
  view.label(CX,342,334,16,known,pocket::ink);
  view.button({84,354,56,36},"<",pocket::ice);
  view.button({326,354,56,36},">",pocket::ice);
  view.label(CX,372,179,17,frame,pocket::ink);
}

StrId personalityNameId(PetPersonality p) {
  switch (p) {
    case PERS_PLAYFUL: return S_PERS_PLAYFUL;
    case PERS_BRAVE: return S_PERS_BRAVE;
    case PERS_CALM: return S_PERS_CALM;
    case PERS_LAZY: return S_PERS_LAZY;
    default: return S_PERS_BALANCED;
  }
}

StrId personalityHintId(PetPersonality p) {
  switch (p) {
    case PERS_PLAYFUL: return S_PERS_PLAYFUL_HINT;
    case PERS_BRAVE: return S_PERS_BRAVE_HINT;
    case PERS_CALM: return S_PERS_CALM_HINT;
    case PERS_LAZY: return S_PERS_LAZY_HINT;
    default: return S_PERS_BALANCED_HINT;
  }
}

uint16_t personalityColor(PetPersonality p) {
  switch (p) {
    case PERS_PLAYFUL: return UI_BAR_WARN;
    case PERS_BRAVE: return UI_BAR_BAD;
    case PERS_CALM: return 0x4C98;
    case PERS_LAZY: return 0xB3C8;
    default: return UI_BAR_OK;
  }
}

void drawPersonalityRecord(int x, int y, const char *label, uint16_t val, uint16_t color) {
  pocket::View v{gfx->getFramebuffer()};
  v.panel({x,y,111,39},12,pocket::ice);
  v.panel({x+5,y+9,5,21},2,color);
  char num[8];
  snprintf(num,sizeof num,"%u",val);
  v.label(x+42,y+20,60,15,label,pocket::ink);
  v.label(x+91,y+20,34,17,num,pocket::ink);
}

// pagina 1: personalidad calculada + records largos, sin tocar balance
void renderCardPersonality() {
  PetPersonality pers = pet.personality();
  const char *title = T(S_PERSONALITY);
  const char *name = T(personalityNameId(pers));
  const char *hint = T(personalityHintId(pers));
  uint16_t col = personalityColor(pers);

  pen.setTextColor(UI_INK);
  pen.setTextSize(3);
  pen.setCursor(CX - strlen(title) * 9, 44);
  pen.print(title);

  gfx->fillRoundRect(62, 86, 342, 70, 16, pocket::ink);
  gfx->fillCircle(88,112,9,col);
  pen.setTextColor(UI_BG_DAY);
  int nts = (strlen(name) <= 10) ? 3 : 2;
  pen.setTextSize(nts);
  pen.setCursor(CX - strlen(name) * (nts == 3 ? 9 : 6), nts == 3 ? 104 : 111);
  pen.print(name);
  pen.setTextSize(2);
  pen.setCursor(CX - strlen(hint) * 6, 136);
  pen.print(hint);

  drawCardStat(182, T(S_VIN), pet.bond, 100, C565(0xd4, 0x52, 0x7e));
  drawCardStat(220, T(S_BAR_JOY), pet.joy, 100, UI_BAR_WARN);

  char age[20];
  snprintf(age, sizeof(age), T(S_AGE_DAYS_FMT), (unsigned long)(pet.ageMinutes / 1440));
  pen.setTextColor(UI_TRACK);
  pen.setTextSize(2);
  pen.setCursor(CX - strlen(age) * 6, 245);
  pen.print(age);

  pen.setTextColor(UI_INK);
  pen.setTextSize(2);
  pen.setCursor(CX - strlen(T(S_RECORDS)) * 6, 270);
  pen.print(T(S_RECORDS));
  drawPersonalityRecord(61, 294, W(W_RUN_GAME), pet.gameHi, UI_BAR_OK);
  drawPersonalityRecord(178, 294, W(W_RAIN_GAME), pet.catchHi, UI_BAR_WARN);
  drawPersonalityRecord(295, 294, W(W_GUARD_GAME), pet.memoHi, 0x4C98);
  drawPersonalityRecord(61, 340, T(S_GAME_CLEAN), pet.cleanHi, UI_BAR_OK);
  drawPersonalityRecord(178, 340, T(S_GAME_TYPE), pet.typeHi, 0xF3B7);
  drawPersonalityRecord(295, 340, T(S_BATTLE), pet.bestBattleStreak, UI_BAR_BAD);
}

StrId dailyGoalLabelId(uint8_t goalType) {
  switch (goalType) {
    case DAILY_GOAL_CARE: return S_GOAL_CARE;
    case DAILY_GOAL_PLAY: return S_GOAL_PLAY;
    case DAILY_GOAL_BATTLE: return S_GOAL_BATTLE;
    case DAILY_GOAL_CATCH: return S_GOAL_CATCH;
    case DAILY_GOAL_MEMO: return S_GOAL_MEMO;
    default: return S_GOAL_CARE;
  }
}

uint16_t dailyGoalColor(uint8_t goalType) {
  switch (goalType) {
    case DAILY_GOAL_CARE: return C565(0xd4, 0x52, 0x7e);
    case DAILY_GOAL_PLAY: return UI_BAR_WARN;
    case DAILY_GOAL_BATTLE: return UI_BAR_BAD;
    case DAILY_GOAL_CATCH: return UI_BAR_OK;
    case DAILY_GOAL_MEMO: return 0x4C98;
    default: return UI_INK;
  }
}

void drawDailyGoalRow(int y, uint8_t idx) {
  uint8_t type = pet.dailyGoalType[idx];
  uint8_t target = pet.dailyGoalTarget(type);
  uint8_t progress = pet.dailyGoalProgress[idx] > target ? target : pet.dailyGoalProgress[idx];
  bool done = pet.dailyGoalComplete(idx);
  pocket::View v{gfx->getFramebuffer()};
  v.panel({61,y,344,60},16,done?pocket::mint:pocket::ice);
  v.label(183,y+21,223,18,T(dailyGoalLabelId(type)),pocket::ink);
  char prog[14];
  snprintf(prog,sizeof prog,"%u/%u",progress,target);
  v.label(349,y+21,90,17,done?T(S_DONE):prog,pocket::ink);
  v.meter(CX,y+39,290,progress,target,dailyGoalColor(type));
}

void renderCardDaily() {
  pet.ensureDailyGoals();
  pen.setTextColor(UI_INK);
  pen.setTextSize(3);
  pen.setCursor(CX - strlen(T(S_DAILY)) * 9, 44);
  pen.print(T(S_DAILY));
  const char *phase = T(dayPhaseTextId(currentDayPhase()));
  pen.setTextColor(UI_TRACK);
  pen.setTextSize(2);
  pen.setCursor(CX - strlen(phase) * 6, 74);
  pen.print(phase);

  uint8_t done = 0;
  for (uint8_t i = 0; i < DAILY_GOAL_COUNT; i++) {
    if (pet.dailyGoalComplete(i)) done++;
    drawDailyGoalRow(104 + i * 70, i);
  }

  char bonus[24];
  snprintf(bonus, sizeof(bonus), "%s %u/%u", T(S_REWARD), done, DAILY_GOAL_COUNT);
  pen.setTextColor(done == DAILY_GOAL_COUNT ? UI_BAR_OK : UI_TRACK);
  pen.setTextSize(2);
  pen.setCursor(CX - strlen(bonus) * 6, 324);
  pen.print(bonus);
}

#define BOX_ROWS 5

bool boxComesBefore(int16_t a, int16_t b) {
  if (boxSort == 1) {
    const DexEntry &da = DEX_TBL[a];
    const DexEntry &db = DEX_TBL[b];
    if (da.type1 != db.type1) return da.type1 < db.type1;
    if (da.type2 != db.type2) return da.type2 < db.type2;
  } else if (boxSort == 2) {
    bool ra = pet.isRegistered(a);
    bool rb = pet.isRegistered(b);
    if (ra != rb) return ra;
  }
  return a < b;
}

uint16_t boxBuildList(int16_t *out) {
  uint16_t n = 0;
  for (int16_t dex = 1; dex <= DEX_COUNT; dex++)
    if (pet.isCaught(dex)) out[n++] = dex;
  for (uint16_t i = 1; i < n; i++) {
    int16_t v = out[i];
    int j = i - 1;
    while (j >= 0 && boxComesBefore(v, out[j])) {
      out[j + 1] = out[j];
      j--;
    }
    out[j + 1] = v;
  }
  return n;
}

uint8_t boxPageCount() {
  uint16_t count = pet.caughtCount();
  uint8_t pages = (count + BOX_ROWS - 1) / BOX_ROWS;
  return pages > 0 ? pages : 1;
}

int16_t boxDexAt(uint16_t index) {
  int16_t list[DEX_COUNT];
  uint16_t n = boxBuildList(list);
  return index < n ? list[index] : 0;
}

const char *boxSortLabel() {
  if (boxSort == 1) return T(S_SORT_TYPE);
  if (boxSort == 2) return T(S_SORT_RAISED);
  return T(S_SORT_DEX);
}

void renderCardBox() {
  uint8_t pages = boxPageCount();
  if (boxPage >= pages) boxPage = pages - 1;

  pocket::View v{gfx->getFramebuffer()};
  bool pl=gLang==LANG_PL;
  v.scene(false,true);
  char title[48];
  snprintf(title,sizeof title,"%s  %d/%d",W(W_SPECIES),pet.caughtCount(),DEX_COUNT);
  v.label(CX,46,263,23,title,pocket::gold);
  snprintf(title,sizeof title,T(S_KNOWN_FMT),pet.knownDexCount(),DEX_COUNT);
  v.label(185,84,200,16,title);
  snprintf(title,sizeof title,T(S_DEX_GOAL_FMT),pet.nextDexGoal());
  v.label(185,106,200,16,title,pocket::mint);
  if (!pet.caughtCount()) {
    balls::ball(v,CX,190,49,0xf228,true);
    v.panel({43,258,380,112},22,pocket::ink);
    v.label(CX,283,358,22,pl?"Tu trafią twoje zdobycze":T(S_NO_CATCHES),pocket::gold);
    if (pl) {
      v.label(CX,316,348,18,"Po walce wybierz ZŁAP.");
      v.label(CX,345,320,18,"Dotknij, gdy widzisz TERAZ!");
    }
    return;
  }
  v.button(balls::sortBox,pl?(boxSort==0?"Numer":boxSort==1?"Żywioł":"Opieka"):boxSortLabel(),pocket::ice,16);
  int16_t list[DEX_COUNT];
  int n=boxBuildList(list);
  for(int i=0;i<BOX_ROWS && boxPage*BOX_ROWS+i<n;++i) {
    int id=list[boxPage*BOX_ROWS+i];
    char types[40];
    typeText(types,sizeof types,DEX_TBL[id]);
    char name[36];
    snprintf(name,sizeof name,"#%03d %s",NATIONAL_ID[id],dexName(id));
    balls::entry(v,i,thumbs.get(id),name,types,pet.isRegistered(id));
  }
  if (boxPage) v.button(balls::prev,"<",pocket::ice,24);
  if (boxPage+1<pages) v.button(balls::next,">",pocket::ice,24);
  snprintf(title,sizeof title,"%d / %d",boxPage+1,pages);
  v.label(CX,366,112,19,title);
}

// pagina 3: combate (4 barras + botones)
void renderCardStats() {
  pocket::View stats{gfx->getFramebuffer()};
  pages::heading(stats,gLang==LANG_PL?"Moja siła":T(S_BATTLE));

  drawCardStat(112, gLang==LANG_PL?"Atak":T(S_STAT_ATK), pet.atkStat(), 260, UI_BAR_BAD);
  drawCardStat(150, gLang==LANG_PL?"Obrona":T(S_STAT_DEF), pet.defStat(), 260, 0x4C98);
  drawCardStat(188, gLang==LANG_PL?"Szybkość":T(S_STAT_SPE), pet.speStat(), 260, UI_BAR_WARN);
  drawCardStat(226, gLang==LANG_PL?"Waga":T(S_STAT_WGT), pet.weight, 100, 0xB3C8);

  char wl[20], bs[18], bb[16];
  snprintf(wl, sizeof(wl), T(S_WL_FMT), pet.battleWins, pet.battleLosses);
  snprintf(bs, sizeof(bs), T(S_BSTREAK_FMT), pet.battleStreak);
  snprintf(bb, sizeof(bb), T(S_BBEST_FMT), pet.bestBattleStreak);
  pocket::View v{gfx->getFramebuffer()};
  v.label(134,266,145,17,wl,pocket::ink);
  v.label(258,266,100,17,bs,pocket::ink);
  v.label(359,266,92,17,bb,pocket::ink);
  v.button({96,290,274,42},gLang==LANG_PL?"Walka":T(S_WILD_BATTLE),pocket::gold);
  v.button({96,339,274,42},gLang==LANG_PL?"Trenuj siłę":T(S_TRAIN_STR),pocket::mint);
}

// pagina 2: medallas con etiqueta descriptiva
void renderCardMedals() {
  int got = 0;
  for (int i = 0; i < MED_COUNT; i++)
    if (pet.hasMedal(1 << i)) got++;
  char head[20];
  snprintf(head, sizeof(head), T(S_MEDALS_FMT), got, MED_COUNT);
  pen.setTextColor(UI_INK);
  pen.setTextSize(3);
  pen.setCursor(CX - strlen(head) * 9, 48);
  pen.print(head);

  for (int i = 0; i < MED_COUNT; i++) {
    int x=i==MED_COUNT-1?145:52+i%2*184,y=93+(i/2)*58;
    bool got=pet.hasMedal(1<<i);
    pocket::View v{gfx->getFramebuffer()};
    v.panel({x,y,176,49},14,got?pocket::mint:pocket::ice);
    v.oval(x+22,y+24,14,14,got?pocket::gold:pocket::track);
    v.label(x+22,y+24,22,17,got?"*":"-",got?pocket::ink:pocket::cream);
    v.label(x+105,y+24,128,16,medalDesc(i),pocket::ink);
  }
}

void renderCardProgress() {
  pen.setTextColor(UI_INK);
  pen.setTextSize(3);
  pen.setCursor(CX - strlen(T(S_PROGRESS)) * 9, 44);
  pen.print(T(S_PROGRESS));

  // nivel grande
  char lv[10];
  snprintf(lv, sizeof(lv), T(S_LVL_FMT), pet.level());
  pen.setTextSize(5);
  pen.setCursor(CX - strlen(lv) * 15, 86);
  pen.print(lv);

  // barra de progreso al siguiente nivel (1 nivel = 60 min de juego)
  uint8_t into = pet.ageMinutes % MINUTES_PER_LEVEL;
  int bx = 93, bw = 280, by = 158, bh = 22;
  gfx->fillRoundRect(bx, by, bw, bh, 6, UI_TRACK);
  int fw = (bw - 4) * into / MINUTES_PER_LEVEL;
  if (fw > 0) gfx->fillRoundRect(bx + 2, by + 2, fw, bh - 4, 5, UI_BAR_OK);
  char nx[26];
  snprintf(nx, sizeof(nx), T(S_NEXT_LVL_FMT), MINUTES_PER_LEVEL - into, pet.level() + 1);
  pen.setTextColor(UI_INK);
  pen.setTextSize(2);
  pen.setCursor(CX - strlen(nx) * 6, by + 32);
  pen.print(nx);

  // estado de evolucion
  pen.setTextColor(UI_TRACK);
  pen.setCursor(CX - strlen(T(S_EVO_LABEL)) * 6, 230);
  pen.print(T(S_EVO_LABEL));
  char evoBuf[28];
  const char *evo;
  uint16_t evoCol = UI_INK;
  if (!pet.hasEvolutionPath(pet.speciesId)) {
    evo = T(S_FINAL_FORM);
  } else {
    int needed = pet.evolutionRequiredLevel();
    if (pet.evolutionUnlocked()) {
      if (pet.canEvolveNow()) { evo = T(S_EVO_READY); evoCol = UI_BAR_OK; }
      else { evo = T(S_EVO_BLOCKED); evoCol = UI_BAR_BAD; }
    } else if (pet.level() >= needed) {
      evo = T(pet.evolutionNeedsMoreBond() ? S_EVO_NEED_BOND : S_EVO_BLOCKED);
      evoCol = UI_BAR_BAD;
    } else {
      snprintf(evoBuf, sizeof(evoBuf), T(S_EVO_IN_FMT), needed - pet.level());
      evo = evoBuf;
    }
  }
  pen.setTextColor(evoCol);
  pen.setCursor(CX - strlen(evo) * 6, 256);
  pen.print(evo);

  // descuidos (retrasan la evolucion)
  char ms[24];
  snprintf(ms, sizeof(ms), T(S_MISTAKES_FMT), pet.careMistakes);
  pen.setTextColor(pet.careMistakes > 0 ? UI_BAR_BAD : UI_INK);
  pen.setCursor(CX - strlen(ms) * 6, 312);
  pen.print(ms);
}

StrId stepRewardTextId(uint8_t index) {
  if (index == 0) return S_ITEM_SNACK;
  if (index == 1) return S_ITEM_ENERGY;
  return S_ITEM_TRAIN;
}

void renderCardSteps() {
  pen.setTextColor(UI_INK);
  pen.setTextSize(3);
  pen.setCursor(CX - strlen(T(S_STEPS)) * 9, 44);
  pen.print(T(S_STEPS));

  char today[28], total[28];
  snprintf(today, sizeof(today), T(S_STEPS_TODAY_FMT), (unsigned long)pet.stepsToday);
  snprintf(total, sizeof(total), T(S_STEPS_TOTAL_FMT), (unsigned long)pet.stepsTotal);
  pocket::View v{gfx->getFramebuffer()};
  v.panel({64,89,164,50},16,pocket::mint);
  v.panel({238,89,164,50},16,pocket::ice);
  v.label(146,114,151,19,today,pocket::ink);
  v.label(320,114,151,19,total,pocket::ink);

  char rank[24], shiny[24], catchBuf[24];
  snprintf(rank, sizeof(rank), T(S_TRAIL_RANK_FMT), pet.stepTrailRank());
  uint16_t units = pet.stepShinyChancePer4096();
  uint16_t denominator = units ? (uint16_t)((4096U + units / 2U) / units) : 0;
  snprintf(shiny, sizeof(shiny), T(S_SHINY_LUCK_FMT), denominator);
  snprintf(catchBuf, sizeof(catchBuf), T(S_CATCH_BONUS_FMT), pet.stepCatchBonus());
  pen.setTextColor(UI_BAR_WARN);
  v.label(CX,156,310,18,rank,pocket::ink);
  v.label(145,182,167,17,shiny,pocket::track);
  v.label(321,182,167,17,catchBuf,pocket::track);
  v.label(CX,209,279,17,T(S_DAILY),pocket::ink);
  for(int i=0;i<STEP_DAILY_GOAL_COUNT;i++) {
    uint32_t goal=pet.stepGoal(i);
    uint32_t progress=pet.stepsToday<goal?pet.stepsToday:goal;
    int y=225+i*53;
    bool done=pet.stepGoalComplete(i);
    char prog[26];
    snprintf(prog,sizeof prog,"%lu / %lu",(unsigned long)progress,(unsigned long)goal);
    v.panel({69,y,328,47},14,done?pocket::mint:pocket::ice);
    v.label(147,y+17,143,17,T(stepRewardTextId(i)),pocket::ink);
    v.label(303,y+17,159,16,done?T(S_DONE):prog,pocket::ink);
    v.meter(CX,y+31,277,progress,goal,pocket::gold);
  }
}

StrId expeditionItemText(ExpeditionItem item) {
  switch (item) {
    case EXP_ITEM_SNACK: return S_ITEM_SNACK;
    case EXP_ITEM_ENERGY: return S_ITEM_ENERGY;
    case EXP_ITEM_CARE: return S_ITEM_CARE;
    case EXP_ITEM_TRAIN: return S_ITEM_TRAIN;
    default: return S_WAIT;
  }
}

StrId expeditionSiteText(ExpeditionSite site) {
  if (site == EXP_SITE_VOLCANO) return S_EXP_VOLCANO;
  if (site == EXP_SITE_FOREST) return S_EXP_FOREST;
  return S_EXP_COAST;
}

uint16_t expeditionSiteColor(ExpeditionSite site) {
  return site == EXP_SITE_VOLCANO ? UI_BAR_BAD : site == EXP_SITE_FOREST ? UI_BAR_OK : 0x4C98;
}

uint16_t expeditionItemColor(ExpeditionItem item) {
  switch (item) {
    case EXP_ITEM_SNACK: return UI_BAR_WARN;
    case EXP_ITEM_ENERGY: return 0x4C98;
    case EXP_ITEM_CARE: return UI_BAR_OK;
    case EXP_ITEM_TRAIN: return UI_BAR_BAD;
    default: return UI_TRACK;
  }
}

uint32_t expeditionNowEpoch() {
  uint32_t nowEpoch = rtcEpoch();
  return nowEpoch ? nowEpoch : pet.lastSeenEpoch;
}

static const int EXP_HUD_X = 289;
static const int EXP_HUD_Y = 85;
static const int EXP_HUD_W = 112;
static const int EXP_HUD_H = 34;

// Der obere Rand des runden Displays ist an den Ecken nicht sichtbar. Der
// Schritt-Chip sitzt deshalb links ueber dem Namen, innerhalb der Kreisflaeche;
// rechts bleibt der Expeditions-Hinweis frei.
static const int STEP_HUD_X = 71;
static const int STEP_HUD_Y = 90;
static const int STEP_HUD_W = 102;
static const int STEP_HUD_H = 22;

bool inStepsHudHit(int16_t x, int16_t y) {
  return x >= STEP_HUD_X && x <= STEP_HUD_X + STEP_HUD_W &&
         y >= STEP_HUD_Y && y <= STEP_HUD_Y + STEP_HUD_H;
}

void openStepsCard() {
  cardOpen = true;
  cardPage = 8;
  expeditionTrainChoiceOpen = false;
  cardDirty = true;
  lockTouchBrief();
  sfxPlay(SFX_MENU);
}

void drawStepsHud() {
  uint16_t color = pet.stepsToday >= 5000UL ? UI_BAR_WARN :
                   pet.stepsToday >= 500UL ? UI_BAR_OK : UI_TRACK;
  char label[24];
  snprintf(label, sizeof(label), "%s %lu", T(S_STEPS), (unsigned long)pet.stepsToday);
  gfx->fillRoundRect(STEP_HUD_X, STEP_HUD_Y, STEP_HUD_W, STEP_HUD_H, 8, UI_WHITE);
  gfx->drawRoundRect(STEP_HUD_X, STEP_HUD_Y, STEP_HUD_W, STEP_HUD_H, 8, color);
  pocket::View{gfx->getFramebuffer()}.label(STEP_HUD_X + STEP_HUD_W/2,
      STEP_HUD_Y + STEP_HUD_H/2,STEP_HUD_W-10,13,label,pocket::ink);
}

bool expeditionHudVisible() {
  if (pet.isEgg() || pet.ceremony || cardOpen || gameOpen || sackOpen || battleOpen ||
      galleryOpen || kbOpen || clockOpen || helpOpen) return false;
  if (gameMenuOpen || feedMenuUntil || confirmUntil || choiceKind || bathUntil ||
      petEventUntil || wildPromptUntil) return false;
  return pet.expeditionHudState(expeditionNowEpoch()) != EXP_HUD_HIDDEN;
}

bool inExpeditionHudHit(int16_t x, int16_t y) {
  return expeditionHudVisible() && x >= EXP_HUD_X && x <= EXP_HUD_X + EXP_HUD_W &&
         y >= EXP_HUD_Y && y <= EXP_HUD_Y + EXP_HUD_H;
}

void openExpeditionCard() {
  cardOpen = true;
  bagOpen=false;
  cardPage = 7;
  expeditionTrainChoiceOpen = false;
  cardDirty = true;
  lockTouchBrief();
  sfxPlay(SFX_MENU);
}

void drawExpeditionHud() {
  if (!expeditionHudVisible()) return;

  uint32_t nowEpoch = expeditionNowEpoch();
  ExpeditionHudState state = pet.expeditionHudState(nowEpoch);
  uint16_t color = state == EXP_HUD_READY ? UI_BAR_OK :
                   state == EXP_HUD_BAG ? UI_BAR_WARN : 0x4C98;
  char label[18];
  if (state == EXP_HUD_ACTIVE) {
    uint32_t left = (pet.expeditionEndEpoch - nowEpoch + 59UL) / 60UL;
    snprintf(label, sizeof(label), "%s %lum", T(expeditionSiteText((ExpeditionSite)pet.expeditionSite)), (unsigned long)left);
  } else if (state == EXP_HUD_READY) {
    snprintf(label, sizeof(label), "%s", T(S_EXP_READY));
  } else {
    snprintf(label, sizeof(label), "%s x%u", T(S_EXP_HUD_BAG), pet.expeditionItemCount());
  }

  gfx->fillRoundRect(EXP_HUD_X, EXP_HUD_Y, EXP_HUD_W, EXP_HUD_H, 8, UI_WHITE);
  gfx->drawRoundRect(EXP_HUD_X, EXP_HUD_Y, EXP_HUD_W, EXP_HUD_H, 8, color);
  gfx->fillCircle(EXP_HUD_X + 17, EXP_HUD_Y + 17, 9, color);
  pen.setTextColor(UI_WHITE);
  pen.setTextSize(1);
  pen.setCursor(EXP_HUD_X + 14, EXP_HUD_Y + 12);
  if (state == EXP_HUD_READY) pen.print("!");
  else if (state == EXP_HUD_BAG) pen.print("+");
  else pen.print(">");
  pen.setTextColor(UI_INK);
  pen.setTextSize(1);
  pen.setCursor(EXP_HUD_X + 31, EXP_HUD_Y + 13);
  pen.print(label);
}

void renderExpeditionTrainChoice() {
  gfx->fillRoundRect(58, 118, 350, 190, 14, UI_WHITE);
  gfx->drawRoundRect(58, 118, 350, 190, 14, UI_INK);
  const char *title = T(S_ITEM_TRAIN);
  pen.setTextColor(UI_INK);
  pen.setTextSize(2);
  pen.setCursor(CX - strlen(title) * 6, 136);
  pen.print(title);

  const StrId labels[3] = { S_TRAIN_ATK, S_TRAIN_DEF, S_TRAIN_SPE };
  const uint8_t values[3] = { pet.trAtk, pet.trDef, pet.trSpe };
  const uint16_t cols[3] = { UI_BAR_BAD, 0x4C98, UI_BAR_WARN };
  for (uint8_t i = 0; i < 3; i++) {
    int x = 74 + i * 108;
    bool usable = values[i] < 100;
    gfx->fillRoundRect(x, 172, 102, 66, 9, usable ? cols[i] : UI_TRACK);
    pen.setTextColor(UI_BG_DAY);
    pen.setTextSize(2);
    const char *label = T(labels[i]);
    pen.setCursor(x + (102 - (int)strlen(label) * 12) / 2, 184);
    pen.print(label);
    if (usable) {
      pen.setTextSize(1);
      pen.setCursor(x + 37, 210);
      pen.print("+2");
    } else {
      const char *maxed = T(S_ITEM_MAXED);
      pen.setTextSize(1);
      pen.setCursor(x + (102 - (int)strlen(maxed) * 6) / 2, 210);
      pen.print(maxed);
    }
  }
  pen.setTextColor(UI_TRACK);
  pen.setTextSize(2);
  pen.setCursor(CX - strlen(T(S_BACK)) * 6, 268);
  pen.print(T(S_BACK));
}

void renderCardExpedition() {
  pocket::View v{gfx->getFramebuffer()};
  bool pl=gLang==LANG_PL;
  v.scene(false,true);
  uint32_t now=expeditionNowEpoch();
  char text[64];
  if(bagOpen && bagExtra) {
    advui::drawBag(v,adventure,bagHint);
    v.button(pages::bag,pl?"Plecak":T(S_INVENTORY),pocket::gold);
    return;
  }
  if(bagOpen) {
    pages::heading(v,pl?"Plecak":T(S_INVENTORY));
    v.label(CX,101,330,17,pl?"Dotknij, żeby użyć":T(S_INVENTORY));
    for(int i=0;i<4;i++) {
      auto r=pages::item(i);
      int n=pet.itemCounts[i];
      v.panel(r,19,n?pocket::cream:pocket::ice);
      auto item=(ExpeditionItem)i;
      v.oval(r.cx()-21,r.y+28,13,13,expeditionItemColor(item));
      snprintf(text,sizeof text,"x%d",n);
      v.label(r.cx()+24,r.y+28,65,21,text,pocket::ink);
      v.label(r.cx(),r.y+62,146,18,T(expeditionItemText(item)),pocket::ink);
    }
    if(expeditionTrainChoiceOpen) renderExpeditionTrainChoice();
    else v.button(pages::bag,W(W_MORE),pocket::gold);
    return;
  }
  pages::heading(v,pl?"Wyprawa":T(S_EXPEDITION));
  if(pet.expeditionReady(now) || pet.expeditionActive(now)) {
    v.panel({53,96,360,122},21,pocket::cream);
    v.label(CX,119,300,18,T(expeditionSiteText((ExpeditionSite)pet.expeditionSite)),pocket::track);
    bool ready=pet.expeditionReady(now);
    if(ready) snprintf(text,sizeof text,T(S_FOUND_ITEM_FMT),T(expeditionItemText(pet.expeditionReward())));
    else snprintf(text,sizeof text,T(S_EXP_IN_FMT),(unsigned)((pet.expeditionEndEpoch-now+59UL)/60UL));
    v.label(CX,155,338,23,text,pocket::ink);
    snprintf(text,sizeof text,T(S_EXP_WALK_PROGRESS),pet.expeditionSteps,Pet::expeditionStepGoal(pet.expeditionMinutes));
    v.label(CX,192,320,18,pet.expeditionWalkBonusEarned()?T(S_EXP_WALK_EARNED):text,pocket::track);
    if(ready) v.button(pages::claim,T(S_EXP_CLAIM),pocket::mint);
    else v.label(CX,263,280,21,T(S_WAIT));
  } else {
    snprintf(text,sizeof text,T(S_EXP_SEALS_FMT),pet.hoennSealCount());
    v.label(CX,87,300,16,text);
    for(int i=0;i<3;i++) {
      auto site=(ExpeditionSite)i;
      v.button(pages::site(i),T(expeditionSiteText(site)),expeditionSiteChoice==site?pocket::gold:pocket::cream,17);
      auto r=pages::trip(i);
      int mins=pages::minutes[i];
      bool available=pet.canStartExpedition(mins,now);
      v.panel(r,18,available?pocket::mint:pocket::ice);
      snprintf(text,sizeof text,"%d min",mins);
      v.label(r.cx(),213,104,21,text,pocket::ink);
      snprintf(text,sizeof text,pl?"-%d energii":"-%d ENE",Pet::expeditionEnergyCost(mins));
      v.label(r.cx(),241,109,16,text,pocket::ink);
      snprintf(text,sizeof text,T(S_EXP_WALK_PROGRESS),0,Pet::expeditionStepGoal(mins));
      v.label(r.cx(),266,108,15,text,pocket::ink);
    }
    v.label(CX,175,343,17,pl?"Wybierz czas, żeby ruszyć":T(S_EXPEDITION));
    snprintf(text,sizeof text,T(S_NEED_ENE_FMT),12);
    if(pet.expeditionInventoryFull() || pet.energy<12)
      v.label(CX,307,340,17,pet.expeditionInventoryFull()?T(S_INV_FULL):text,pocket::gold);
  }
  v.button(pages::bag,pl?"Otwórz plecak":T(S_INVENTORY),pocket::ice);
}

void expeditionCardTap(int16_t x, int16_t y) {
  if (expeditionTrainChoiceOpen) {
    if (y >= 172 && y <= 238 && x >= 74 && x <= 398) {
      int8_t stat = (x - 74) / 108;
      if (stat > TRAIN_STAT_SPE || !pet.useExpeditionItem(EXP_ITEM_TRAIN, stat)) sfxPlay(SFX_DENY);
      else sfxPlay(SFX_ITEM_USE);
      expeditionTrainChoiceOpen = false;
      cardDirty = true;
      lockTouchBrief();
      return;
    }
    expeditionTrainChoiceOpen = false;
    cardDirty = true;
    sfxPlay(SFX_TAP);
    return;
  }
  if(bagOpen && pages::bag.hit(x,y)) {
    bagExtra=!bagExtra;
    bagHint=W_AUTO_BALL;
    cardDirty=true;
    lockTouchBrief();
    sfxPlay(SFX_MENU);
    return;
  }
  if(bagOpen && bagExtra) {
    const int at=pages::hit(x,y,BAG_COUNT,pages::item);
    if(at<0) return;
    const bool ball=at==BAG_GOOD_BALL || at==BAG_GREAT_BALL;
    const bool used=!ball && adventure.use((BagItem)at);
    bagHint=ball?W_AUTO_BALL:used?advui::itemText((BagItem)at):W_NOT_NOW;
    sfxPlay(used?SFX_ITEM_USE:ball?SFX_TAP:SFX_DENY);
    cardDirty=true;
    lockTouchBrief();
    return;
  }
  if(!bagOpen && pages::bag.hit(x,y)) {
    bagOpen=true;
    bagExtra=false;
    cardDirty=true;
    lockTouchBrief();
    sfxPlay(SFX_MENU);
    return;
  }
  if(!bagOpen) {
    uint32_t now=expeditionNowEpoch();
    if(pet.expeditionReady(now)) {
      if(!pages::claim.hit(x,y)) return;
      sfxPlay(pet.claimExpedition(now)!=EXP_ITEM_NONE?SFX_EXPEDITION_CLAIM:SFX_DENY);
    } else if(!pet.expeditionActive(now)) {
      int site=pages::hit(x,y,3,pages::site);
      int trip=pages::hit(x,y,3,pages::trip);
      if(site>=0) { expeditionSiteChoice=(ExpeditionSite)site; sfxPlay(SFX_TAP); }
      else if(trip>=0) {
        bool started=pet.startExpedition(pages::minutes[trip],now,(uint8_t)random(100),(uint8_t)random(4),expeditionSiteChoice,(uint8_t)random(100));
        sfxPlay(started?SFX_EXPEDITION_START:SFX_DENY);
      } else return;
    } else return;
    cardDirty=true;
    lockTouchBrief();
    return;
  }
  int item=pages::hit(x,y,4,pages::item);
  if(item<0) return;
  ExpeditionItem selected = (ExpeditionItem)item;
  if (pet.itemCounts[selected] == 0) {
    sfxPlay(SFX_DENY);
    return;
  }
  if (selected == EXP_ITEM_TRAIN) {
    expeditionTrainChoiceOpen = true;
    cardDirty = true;
    sfxPlay(SFX_MENU);
  } else if (pet.useExpeditionItem(selected)) {
    cardDirty = true;
    sfxPlay(SFX_ITEM_USE);
    lockTouchBrief();
  }
}

// ---------- pagina 10: druzyna (aktywny + 5 pokeboli) ----------

static const uint8_t TEAM_NO_SEL = 0xFF;
uint8_t teamSel = TEAM_NO_SEL;        // zaznaczony slot druzyny (0..TEAM_SIZE-1)
bool teamConfirmRelease = false;
bool teamEmptyHint = false;
StrId teamMsg = STR_COUNT;            // STR_COUNT = brak komunikatu

void teamCardReset() {
  pokeboxCardReset();
  teamEmptyHint=false;
  teamSel = TEAM_NO_SEL;
  teamConfirmRelease = false;
  teamMsg = STR_COUNT;
}

void showTeamMessage(StrId id) {
  teamMsg = id;
  cardDirty = true;
}

static void petSlotLabel(const PetSlot &s, char *out, size_t len) {
  char lvl[12];
  snprintf(lvl, sizeof(lvl), T(S_LEVEL_SHORT_FMT), (unsigned)levelForAgeMinutes(s.ageMinutes));
  snprintf(out, len, "%s %s", s.nick[0] ? s.nick : dexName(s.speciesId), lvl);
}

void renderExchange() {
  pocket::View v{gfx->getFramebuffer()};
  v.scene(false,true);
  bool pl=gLang==LANG_PL;
  pages::heading(v,pl?"Wymiana":"Trade");
  auto &game=exchangeGame;
  char line[64];
  if(game.take().uid) {
    snprintf(line,sizeof line,pl?"%s   -   Kod %04u":"%s   -   Code %04u",game.partner()[0]?game.partner():(pl?"Trener":"Trainer"),game.code());
    v.label(CX,88,324,21,line,pocket::gold);
    for(int i=0;i<2;++i) {
      auto &s=i?game.take():game.give();
      int x=i?322:144;
      bool fresh=i && !pet.isCaught(s.speciesId) && !pet.isRegistered(s.speciesId);
      v.label(x,124,165,18,pl?(i?(fresh?"Dostajesz: nowy!":"Dostajesz"):"Oddajesz"):(i?(fresh?"You get: new!":"You get"):"You give"),fresh?pocket::mint:pocket::cream);
      balls::portrait(v,thumbs.get(s.speciesId),x,184,86);
      v.label(x,244,170,20,dexName(s.speciesId));
      snprintf(line,sizeof line,pl?"Poz. %u%s":"Lv. %u%s",levelForAgeMinutes(s.ageMinutes),s.flags&SLOT_FLAG_SHINY?" *":"");
      v.label(x,269,160,17,line,pocket::ice);
    }
  } else {
    balls::portrait(v,thumbs.get(game.give().speciesId),CX,176,112);
    v.label(CX,260,350,20,pl?"Otwórz Wymianę u kolegi":"Open Trade on both devices");
  }
  auto st=game.state();
  bool offer=st==Trade::Offer && game.take().uid;
  const char *msg=st==Trade::Success?"Wymiana udana!":st==Trade::Cancel?"Anulowano":
    st==Trade::Error?(game.pending()?"Wznówcie wymianę razem":"Błąd zapisu"):
    st==Trade::Ready?"Czekam na zgodę":st>=Trade::Vote?"Zapisuję, zostańcie blisko":
    offer?"Porównajcie kody":"Szukam trenera...";
  if(!pl) msg=st==Trade::Success?"Trade complete!":st==Trade::Cancel?"Cancelled":
    st==Trade::Error?(game.pending()?"Resume on both devices":"Save failed"):
    st==Trade::Ready?"Waiting for your friend":st>=Trade::Vote?"Saving, stay close":
    offer?"Check both codes":"Looking for a trainer";
  v.label(CX,310,350,21,msg,pocket::gold);
  if(offer) v.button(balls::accept,pl?"Wymień":"Trade",pocket::mint);
  v.button(balls::cancel,pl?(st<Trade::Vote?"Anuluj":"Zamknij"):(st<Trade::Vote?"Cancel":"Close"),pocket::ice);
}

void renderCardTeam() {
  pocket::View v{gfx->getFramebuffer()};
  bool pl=gLang==LANG_PL;
  bool selected=teamSel<TEAM_SIZE && petTeam.occupied(teamSel);
  PetSlot member=selected ? petTeam.slot(teamSel) : pet.snapshot();
  char name[64];
  if (petSlotEmpty(member)) snprintf(name,sizeof name,"%s",T(S_EGG_HDR));
  else petSlotLabel(member,name,sizeof name);
  if (member.flags & SLOT_FLAG_SHINY) strncat(name," *",sizeof(name)-strlen(name)-1);
  balls::stage(v,pl?"Moja drużyna":T(S_TEAM),name,thumbs.get(member.speciesId));
  for(int i=0;i<=TEAM_SIZE;++i) {
    PetSlot s=i?petTeam.slot(i-1):pet.snapshot();
    balls::slot(v,i,false,selected?i==teamSel+1:i==0,!petSlotEmpty(s),thumbs.get(s.speciesId));
  }
  if(!petSlotEmpty(member) && !teamConfirmRelease) balls::favoriteButton(v,member.flags&SLOT_FLAG_FAVORITE);
  const char *hint=teamMsg!=STR_COUNT?T(teamMsg):pl?"Dotknij kulki, żeby zobaczyć":T(S_TEAM);
  if(teamEmptyHint && pl) hint="Wolne miejsce na nowego stworka";
  if(selected && teamConfirmRelease) {
    snprintf(name,sizeof name,pl?"Wypuścić %s na zawsze?":T(S_RELEASE_FMT),member.nick[0]?member.nick:dexName(member.speciesId));
    hint=name;
  }
  v.label(CX,320,368,18,hint,pocket::gold);
  if(exchangeGame.pending()) {
    v.button(resumeTrade,pl?"Wznów wymianę":"Resume trade",pocket::gold);
  } else if(selected && !teamConfirmRelease) {
    v.button(chooseMember,pl?"Wybierz":gLang==LANG_EN?"Choose":T(S_SWAP),pocket::mint);
    v.button(tradeMember,pl?"Wymień":"Trade",pocket::gold);
    v.button(freeMember,pl?"Wypuść":T(S_RELEASE_BTN),pocket::ice);
  } else if(selected) {
    balls::holdButton(v,balls::accept,T(S_HOLD),releaseHold.percent(millis()));
    v.button(balls::cancel,T(S_NO),pocket::ice);
  } else if(pl) {
    v.label(CX,365,333,17,petTeam.count()?"Pierwsza kulka jest twoja":"Złap stworka i dodaj do drużyny");
  }
}

static StrId swapBlockText(SwapBlock b) {
  switch (b) {
    case SWAP_EGG: return S_SWAP_EGG;
    case SWAP_EXPEDITION: return S_SWAP_EXPEDITION;
    case SWAP_SLEEPING: return S_SWAP_SLEEPING;
    default: return S_SWAP_NO;
  }
}

static void toggleTeamFavorite() {
  const bool reserve = petTeam.occupied(teamSel);
  if (!reserve && pet.isEgg()) return;
  bool ok = !petTeam.journalPending();  // dziennik trzyma kopie rekordu: zmiana flagi rozjechalaby go
  if (ok && reserve) ok = petTeam.setFavorite(teamSel, !petTeam.favorite(teamSel));
  else if (ok) ok = pet.setFavorite(!pet.favorite);
  teamMsg = ok ? STR_COUNT : S_SWAP_NO;
  sfxPlay(ok ? SFX_TAP : SFX_DENY);
  cardDirty = true;
  lockTouchBrief();
}

static void releaseTeamMember() {
  const bool ok = petTeam.release(teamSel);
  if (ok) teamSel = TEAM_NO_SEL;
  teamMsg = ok ? STR_COUNT : S_SWAP_NO;
  sfxPlay(ok ? SFX_BYE : SFX_DENY);
  teamConfirmRelease = false;
}

bool teamCardTap(int16_t x, int16_t y) {
  if (y >= 400) { teamCardReset(); return false; }  // dolny pasek: wyjscie z karty (obsluguje wywolujacy)
  pokebox_transfer::reconcile(petTeam, pokebox);     // klon po nieudanym transferze znika, zanim slot sie zmieni
  int r=balls::pick(x,y,false);
  if (r>=0) {
    teamEmptyHint=r>0 && !petTeam.occupied(r-1);
    teamSel = r>0 && !teamEmptyHint ? r-1 : TEAM_NO_SEL;
    teamConfirmRelease = false;
    teamMsg = STR_COUNT;
    cardDirty = true;
    sfxPlay(SFX_TAP);
    return true;
  }
  bool resume=exchangeGame.pending();
  if (!teamConfirmRelease && balls::favorite.hit(x,y)) {
    toggleTeamFavorite();
    return true;
  }
  if (!resume && !teamConfirmRelease && petTeam.favorite(teamSel) && (tradeMember.hit(x,y) || freeMember.hit(x,y))) {
    showTeamMessage(S_FAV_LOCK);
    sfxPlay(SFX_DENY);
    lockTouchBrief();
    return true;
  }
  if(resume || (!teamConfirmRelease && petTeam.occupied(teamSel) && tradeMember.hit(x,y))) {
    if(!resume || resumeTrade.hit(x,y)) {
      if(pvpAppActive() || pvpAppRadioOn() || battleOpen || wildPromptUntil ||
         !exchangeGame.begin(teamSel,esp_random(),millis()))
        teamMsg=swapBlockText(petTeam.swapBlock(teamSel,false));
      cardDirty=true;
      lockTouchBrief(350);
    }
    return true;
  }
  bool left=(teamConfirmRelease?balls::accept:chooseMember).hit(x,y);
  bool right=(teamConfirmRelease?balls::cancel:freeMember).hit(x,y);
  if (teamSel<TEAM_SIZE && petTeam.occupied(teamSel) && (left || right)) {
    lockTouchBrief();
    if (teamConfirmRelease) {
      if (right) { teamConfirmRelease = false; sfxPlay(SFX_TAP); }
    } else if (left) {
      bool busy = pvpAppActive() || pvpAppRadioOn() || choiceKind || confirmUntil || feedMenuUntil ||
                  kbOpen || battleOpen || wildPromptUntil;
      SwapBlock b = petTeam.swapBlock(teamSel, busy);
      if (b == SWAP_OK && petTeam.swapWith(teamSel, busy)) {
        // dialogi i menu otwarte dla poprzedniego stworka nie moga zadzialac na nowym
        choiceKind = 0; confirmUntil = 0; feedMenuUntil = 0; petEventUntil = 0; wildPromptUntil = 0;
        beh.mode = 0;
        teamMsg = S_SWAPPED;
        teamSel = TEAM_NO_SEL;
        sfxPlay(SFX_MENU);
      } else {
        teamMsg = swapBlockText(b == SWAP_OK ? SWAP_JOURNAL : b);
        sfxPlay(SFX_DENY);
      }
    } else if (right) {
      teamConfirmRelease = true;
      sfxPlay(SFX_TAP);
    }
    cardDirty = true;
    return true;
  }
  return true;  // reszta obszaru karty nic nie robi
}

// ---------- pagina 11: Pokebox (400 osobnikow poza druzyna) ----------

enum PokeboxMode : uint8_t { PBM_LIST, PBM_DETAIL, PBM_STOW };
PokeboxMode pbMode = PBM_LIST;
uint8_t pbPage = 0;
uint32_t pbSelUid = 0;                // zaznaczony osobnik Pokeboksu (po uid, nie po indeksie widoku)
uint8_t pbTeamSel = TEAM_NO_SEL;      // zaznaczona kulka druzyny w trybie Wsadz
bool pbConfirmRelease = false;
StrId pbMsg = STR_COUNT;
uint8_t pbFilter = pokebox_view::FILTER_ALL;
uint8_t pbSort = pokebox_view::SORT_NUMBER;
constexpr pocket::Rect pbDex{177,75,112,40}, pbList{155,237,156,50};
bool pbActiveHint = false;
constexpr pocket::Rect pbStow{176,344,114,46}, pbTrade{66,90,84,54};
constexpr int PB_ROWS = 5;

void pokeboxCardReset() {
  pbActiveHint = false;
  pbMode = PBM_LIST;
  pbSelUid = 0;
  pbTeamSel = TEAM_NO_SEL;
  pbConfirmRelease = false;
  pbMsg = STR_COUNT;
}

static const char *petSlotName(const PetSlot &s) { return s.nick[0] ? s.nick : dexName(s.speciesId); }

static uint16_t pokeboxView(uint16_t *out) {
  uint16_t n = pokebox_view::build(pokebox, pbFilter, (pokebox_view::Sort)pbSort, petSlotName, out);
  if (n || !pbFilter) return n;
  pbFilter = pokebox_view::FILTER_ALL;  // ostatni pasujacy stworek zniknal
  return pokebox_view::build(pokebox, pbFilter, (pokebox_view::Sort)pbSort, petSlotName, out);
}

static bool pokeboxBusy() {
  return pvpAppActive() || pvpAppRadioOn() || exchangeGame.active() || exchangeGame.pending() ||
         choiceKind || confirmUntil || feedMenuUntil || kbOpen || battleOpen || wildPromptUntil;
}

static StrId pokeboxResultText(pokebox_transfer::Result r) {
  using namespace pokebox_transfer;
  switch (r) {
    case TR_BOX_FULL: return S_PBX_FULL;
    case TR_TEAM_FULL: return S_TEAM_FULL;
    case TR_UNAVAILABLE: return S_PBX_LOCKED;
    case TR_BUSY: case TR_JOURNAL: case TR_BAD_INDEX: return S_SWAP_NO;
    case TR_FAVORITE: return S_FAV_LOCK;
    case TR_LEFT_COPY: return S_PBX_TOOK;  // stworek jest po stronie docelowej, kopia zrodlowa zniknie przy dedupie
    default: return S_PBX_FAILED;
  }
}

void renderCardPokebox() {
  pocket::View v{gfx->getFramebuffer()};
  bool pl=gLang==LANG_PL;
  char title[48], name[40], lvl[12];
  if (pbMode == PBM_DETAIL && pokebox.find(pbSelUid) < 0) pbMode = PBM_LIST;
  if (pbMode == PBM_DETAIL) {
    PetSlot s = pokebox.at((uint16_t)pokebox.find(pbSelUid));
    petSlotLabel(s, name, sizeof name);
    if (s.flags & SLOT_FLAG_SHINY) strncat(name, " *", sizeof(name) - strlen(name) - 1);
    balls::stage(v, T(S_PBX_TITLE), name, thumbs.get(s.speciesId));
    const bool full = petTeam.firstFree() < 0;
    const char *hint = full && pokebox.full() ? W(W_NO_SPACE) :
      pbMsg == S_PBX_STOWED ? W(W_IN_BOX) : pbMsg != STR_COUNT ? T(pbMsg) :
      full ? (pl ? "Drużyna pełna" : T(S_TEAM_FULL)) : "";
    if (pbConfirmRelease) {
      snprintf(title, sizeof title, pl ? "Wypuścić %s na zawsze?" : T(S_RELEASE_FMT), s.nick[0] ? s.nick : dexName(s.speciesId));
      hint = title;
    }
    v.label(CX, 320, 368, 18, hint, pocket::gold);
    if (pbConfirmRelease) balls::holdButton(v, balls::accept, T(S_HOLD), releaseHold.percent(millis()));
    else {
      balls::favoriteButton(v, s.flags & SLOT_FLAG_FAVORITE);
      v.button(pbTrade, W(W_DO_TRADE), pocket::gold, 17);
      v.button(pbList, pl ? "Lista" : T(S_PBX_TITLE), pocket::ice, 18);
      v.button(balls::accept, full && !pokebox.full() ? W(W_FREE_SLOT) : W(W_TO_TEAM), pocket::mint, 18);
    }
    v.button(balls::cancel, pbConfirmRelease ? T(S_NO) : (pl ? "Wypuść" : T(S_RELEASE_BTN)), pocket::ice);
    return;
  }
  if (pbMode == PBM_STOW) {
    bool sel = pbTeamSel < TEAM_SIZE && petTeam.occupied(pbTeamSel);
    PetSlot s = sel ? petTeam.slot(pbTeamSel) : pet.snapshot();
    if (petSlotEmpty(s)) snprintf(name, sizeof name, "%s", T(S_EGG_HDR)); else petSlotLabel(s, name, sizeof name);
    balls::stage(v, T(S_PBX_TITLE), name, thumbs.get(s.speciesId));
    for (int i = 0; i <= TEAM_SIZE; ++i) {
      PetSlot t = i ? petTeam.slot(i - 1) : pet.snapshot();
      balls::slot(v, i, false, sel ? i == pbTeamSel + 1 : false, !petSlotEmpty(t), thumbs.get(t.speciesId));
    }
    const char *hint = pbActiveHint ? W(W_ACTIVE_FIRST) : pbMsg != STR_COUNT ? T(pbMsg) :
      !petTeam.count() ? W(W_EMPTY_RESERVE) : sel ? "" : W(W_PICK_RESERVE);
    v.label(CX, 320, 358, 18, hint, pocket::gold);
    v.button(balls::accept, W(W_TO_BOX), sel ? pocket::mint : 0x94f3);
    v.button(balls::cancel, pbSelUid ? T(S_BACK) : T(S_PBX_TITLE), pocket::ice, 17);
    return;
  }
  v.scene(false, true);
  static uint16_t view[PBX_CAPACITY];  // nie na stosie petli: tapniecie schodzi do NVS i flash
  uint16_t n = pokeboxView(view);
  uint8_t pages = (uint8_t)((n + PB_ROWS - 1) / PB_ROWS);
  if (!pages) pages = 1;
  if (pbPage >= pages) pbPage = pages - 1;
  if (pbFilter) snprintf(title, sizeof title, "%s  %u", T(S_PBX_TITLE), (unsigned)n);
  else snprintf(title, sizeof title, "%s  %u/%u", T(S_PBX_TITLE), (unsigned)n, (unsigned)PBX_CAPACITY);
  if (pages > 1) snprintf(title + strlen(title), sizeof(title)-strlen(title), "   %u/%u", unsigned(pbPage+1), unsigned(pages));
  if (!pokebox.writable()) v.label(CX, 46, 263, 20, T(S_PBX_LOCKED), 0xfacf);
  else if (pbMsg == S_PBX_FULL) v.label(CX, 46, 253, 17, W(petTeam.firstFree()<0 ? W_NO_SPACE : W_BOX_SPACE), pocket::gold);
  else if (pbMsg != STR_COUNT) {
    const char *notice = pbMsg == S_PBX_TOOK ? W(W_IN_TEAM) :
      pbMsg == S_PBX_STOWED ? W(W_IN_BOX) : T(pbMsg);
    v.label(CX, 46, 245, 20, notice, pocket::mint);
  }
  else v.label(CX, 46, 242, 23, title, pocket::gold);
  v.button(pbDex, W(W_SPECIES), pocket::gold, 16);
  if (n) {
    const bool hearts = pbFilter == pokebox_view::FILTER_FAVORITE;
    const char *filter = hearts ? "" : pbFilter == pokebox_view::FILTER_ALL ? T(S_FILTER_ALL) :
      pbFilter == pokebox_view::FILTER_SHINY ? "Shiny" : regions[pbFilter - pokebox_view::FILTER_REGION].name;
    v.button(balls::filterBox, filter, pocket::mint, 16);
    if (hearts) balls::heart(v, balls::filterBox.cx(), balls::filterBox.cy() - 2, 24, balls::heartRed);
    v.button(balls::sortBox, pbSort == pokebox_view::SORT_NAME ? "A-Z" : pbSort == pokebox_view::SORT_LEVEL ? (pl ? "Poziom" : "Lv") : pbSort == pokebox_view::SORT_RECENT ? W(W_RECENT) : "Nr", pocket::ice, 16);
  }
  if (!n && pokebox.writable()) {
    balls::ball(v, CX, 190, 49, 0xf228, true);
    v.panel({43, 258, 380, 60}, 22, pocket::ink);
    v.label(CX, 288, 358, 22, T(S_PBX_EMPTY), pocket::gold);
  }
  for (int i = 0; i < PB_ROWS && pbPage * PB_ROWS + i < n; ++i) {
    const PetSlot &s = pokebox.at(view[pbPage * PB_ROWS + i]);
    snprintf(lvl, sizeof lvl, T(S_LEVEL_SHORT_FMT), (unsigned)levelForAgeMinutes(s.ageMinutes));
    balls::entry(v, i, thumbs.get(s.speciesId), petSlotName(s), lvl, s.flags & SLOT_FLAG_SHINY, s.flags & SLOT_FLAG_FAVORITE);
  }
  if (pbPage) v.button(balls::prev, "<", pocket::ice, 24);
  if (pbPage + 1 < pages) v.button(balls::next, ">", pocket::ice, 24);
  if (pokebox.writable()) v.button(pbStow, W(W_FROM_TEAM), pocket::mint, 16);
}

static void pokeboxApply(pokebox_transfer::Result r, StrId ok) {
  pbMsg = r == pokebox_transfer::TR_OK ? ok : pokeboxResultText(r);
  sfxPlay(r == pokebox_transfer::TR_OK ? SFX_ITEM_USE : SFX_DENY);
}

static void releaseFromPokebox() {
  auto r = pokebox_transfer::release(petTeam, pokebox, pbSelUid);
  pokeboxApply(r, STR_COUNT);
  if (r == pokebox_transfer::TR_OK) { pbMode = PBM_LIST; pbSelUid = 0; }
  pbConfirmRelease = false;
}

const pocket::Rect *releaseTarget() {
  if (screenOff || kbOpen || exchangeGame.active() || party.active()) return nullptr;
  if (cardOpen) {
    const bool team = cardPage == 10 && teamConfirmRelease && petTeam.occupied(teamSel);
    const bool box = cardPage == 11 && pbMode == PBM_DETAIL && pbConfirmRelease;
    return team || box ? &balls::accept : nullptr;
  }
  if (clockOpen && copyPage > 0) return &balls::accept;
  if (galleryOpen || gameOpen || sackOpen || battleOpen || helpOpen || clockOpen || gameMenuOpen || pet.ceremony) return nullptr;
  return deadlineActive(millis(), confirmUntil) ? &releaseYes : nullptr;
}

// wywolywane tylko po pelnym przytrzymaniu przycisku z releaseTarget()
void releaseConfirmed() {
  if (clockOpen) {
    restoreCopy();
    clockDirty = true;
    return;
  }
  if (!cardOpen) {
    confirmUntil = 0;
    pet.release();
    markUiDirty();
  } else {
    if (cardPage == 10) releaseTeamMember();
    else releaseFromPokebox();
    cardDirty = true;
  }
}

bool pokeboxCardTap(int16_t x, int16_t y) {
  if (y >= 400) { pokeboxCardReset(); return false; }  // dolny pasek obsluguje wywolujacy
  cardDirty = true;
  if (pbMode == PBM_DETAIL) {
    bool left = balls::accept.hit(x, y), right = balls::cancel.hit(x, y);
    if (pbConfirmRelease) {
      if (right) { pbConfirmRelease = false; sfxPlay(SFX_TAP); }
    } else if (pbList.hit(x,y)) {
      pokeboxCardReset(); sfxPlay(SFX_TAP);
    } else if (pbTrade.hit(x, y)) {
      lockTouchBrief(350);
      pokebox_transfer::reconcile(petTeam, pokebox);
      const int16_t at = pokebox.find(pbSelUid);
      const bool loved = at >= 0 && (pokebox.at((uint16_t)at).flags & SLOT_FLAG_FAVORITE);
      const bool ok = at >= 0 && !loved && !pokeboxBusy() && exchangeGame.beginBox(pbSelUid, esp_random(), millis());
      pbMsg = ok ? STR_COUNT : loved ? S_FAV_LOCK : S_SWAP_NO;
      sfxPlay(ok ? SFX_MENU : SFX_DENY);
    } else if (balls::favorite.hit(x, y) && exchangeGame.pending()) {
      pbMsg = S_SWAP_NO;  // dziennik wymiany trzyma kopie rekordu
      sfxPlay(SFX_DENY);
    } else if (balls::favorite.hit(x, y)) {
      lockTouchBrief(1800);
      pokebox_transfer::reconcile(petTeam, pokebox);  // serce na kopii-duplikacie zniknelaby razem z nia
      const int16_t at = pokebox.find(pbSelUid);
      const bool ok = at >= 0 && pokebox.setFavorite(pbSelUid, !(pokebox.at((uint16_t)at).flags & SLOT_FLAG_FAVORITE));
      pbMsg = ok ? STR_COUNT : S_PBX_FAILED;
      sfxPlay(ok ? SFX_TAP : SFX_DENY);
    } else if (left) {
      if (petTeam.firstFree()<0 && !pokebox.full() && pokebox.writable()) {
        lockTouchBrief();
        // Keep the requested UID until the player frees a reserve slot.
        pbMode=PBM_STOW; pbMsg=STR_COUNT; pbActiveHint=false; pbTeamSel=TEAM_NO_SEL;
        sfxPlay(SFX_TAP);
        return true;
      }
      lockTouchBrief(1800);
      auto r = pokebox_transfer::take(petTeam, pokebox, pbSelUid, pokeboxBusy());
      pokeboxApply(r, S_PBX_TOOK);
      if (r == pokebox_transfer::TR_OK) { pbMode = PBM_LIST; pbSelUid = 0; }
    } else if (right) {
      const int16_t at = pokebox.find(pbSelUid);
      const bool loved = at >= 0 && (pokebox.at((uint16_t)at).flags & SLOT_FLAG_FAVORITE);
      pbConfirmRelease = !loved; pbMsg = loved ? S_FAV_LOCK : STR_COUNT; sfxPlay(loved ? SFX_DENY : SFX_TAP);
    } else if (y < 300) {
      pbMode = PBM_LIST; pbSelUid = 0; pbMsg = STR_COUNT; sfxPlay(SFX_TAP);
    }
    return true;
  }
  if (pbMode == PBM_STOW) {
    int r = balls::pick(x, y, false);
    if (r == 0) {
      pbTeamSel=TEAM_NO_SEL; pbActiveHint=true; pbMsg=STR_COUNT; sfxPlay(SFX_DENY);
    } else if (r >= 1) {
      pbActiveHint=false;
      pbTeamSel = petTeam.occupied(r - 1) ? (uint8_t)(r - 1) : TEAM_NO_SEL;
      pbMsg = STR_COUNT; sfxPlay(SFX_TAP);
    } else if (balls::accept.hit(x, y) && pbTeamSel < TEAM_SIZE) {
      lockTouchBrief(1800);
      auto res = pokebox_transfer::stow(petTeam, pokebox, pbTeamSel, pokeboxBusy());
      pokeboxApply(res, S_PBX_STOWED);
      if (res == pokebox_transfer::TR_OK) {
        pbFilter = pokebox_view::FILTER_ALL;
        pbTeamSel = TEAM_NO_SEL;
        pbPage = 0;
        pbMode = pbSelUid ? PBM_DETAIL : PBM_LIST;
      }
    } else if (balls::cancel.hit(x, y)) {
      pbMode = pbSelUid ? PBM_DETAIL : PBM_LIST; pbActiveHint=false; pbTeamSel = TEAM_NO_SEL; pbMsg = STR_COUNT; sfxPlay(SFX_TAP);
    }
    return true;
  }
  static uint16_t view[PBX_CAPACITY];  // nie na stosie petli: tapniecie schodzi do NVS i flash
  uint16_t n = pokeboxView(view);
  uint8_t pages = (uint8_t)((n + PB_ROWS - 1) / PB_ROWS);
  pbMsg = STR_COUNT;
  if (pbDex.hit(x,y)) {
    pokeboxCardReset(); cardPage=3; boxPage=0; lockTouchBrief(); sfxPlay(SFX_TAP); return true;
  }
  if (n && (balls::filterBox.hit(x, y) || balls::sortBox.hit(x, y))) {
    if (balls::filterBox.hit(x, y)) pbFilter = pokebox_view::nextFilter(pokebox, pbFilter);
    else pbSort = (pbSort + 1) % pokebox_view::SORT_COUNT;
    pbPage = 0; sfxPlay(SFX_TAP);
    return true;
  }
  if (balls::prev.hit(x, y) && pbPage > 0) { pbPage--; sfxPlay(SFX_TAP); return true; }
  if (balls::next.hit(x, y) && pbPage + 1 < pages) { pbPage++; sfxPlay(SFX_TAP); return true; }
  if (pbStow.hit(x, y) && pokebox.writable()) {
    if (pokebox.full()) { pbMsg=S_PBX_FULL; sfxPlay(SFX_DENY); return true; }
    pbSelUid=0; pbActiveHint=false;
    pbMode = PBM_STOW; pbTeamSel = TEAM_NO_SEL; pbMsg = STR_COUNT; sfxPlay(SFX_TAP);
    return true;
  }
  int t = balls::boxIndex(x, y);
  if (t >= 0 && pbPage * PB_ROWS + t < n) {
    pbSelUid = pokebox.at(view[pbPage * PB_ROWS + t]).uid;
    pbMode = PBM_DETAIL; pbConfirmRelease = false; pbMsg = STR_COUNT;
    sfxPlay(SFX_TAP);
  }
  return true;
}

void renderCard() {
  if (pvpAppActive()) { renderPvpApp(); return; }
  cardDirty = false;
  if (hats.active && cardPage == 0 && !pet.isEgg()) {
    pocket::View view{gfx->getFramebuffer()};
    const char *goal = nullptr;
    for (uint8_t g = 0; g < GOAL_COUNT; g++)
      if (hats.refused && Adventure::goalCompanion((Goal)g) == hats.refused) goal = W(advui::goalText((Goal)g));
    wardrobe::draw(view,hats,goal);
    drawPocketMon(pmd,pet.speciesId,CX,204,136,86,(uint8_t)(hats.preview | hats.extra << 3));
    flushStampedFrame();
    return;
  }
  hats.active=false;
  pocket::View v{gfx->getFramebuffer()};
  if(cardPage!=3 && cardPage!=10 && cardPage!=11 && cardPage!=7 && cardPage!=ADV_PAGE) pages::paper(v);
  if (cardPage == 0) renderCardProfile();
  else if (cardPage == 1) renderCardPersonality();
  else if (cardPage == 2) renderCardDaily();
  else if (cardPage == 3) renderCardBox();
  else if (cardPage == 4) renderCardStats();
  else if (cardPage == 5) renderCardMedals();
  else if (cardPage == 6) renderCardProgress();
  else if (cardPage == 7) renderCardExpedition();
  else if (cardPage == 8) renderCardSteps();
  else if (cardPage == 9) renderCardPvp();
  else if (cardPage == 10) renderCardTeam();
  else if (cardPage == 11) renderCardPokebox();
  else renderCardAdventure();

  const bool arrows = cardPage!=ADV_PAGE || advMode!=ADV_EAST || voyage.mode==east::Pick;
  pages::nav(v,arrows,arrows);
  flushStampedFrame();
}

// ---------- teclado para renombrar ----------

static const char KB_KEYS[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ.-";  // 28 + DEL + OK = 30


void openKeyboard(uint8_t target) {
  kbOpen = true;
  kbTarget = target;
  keyboardDirty = true;
  lockTouchBrief();
  strncpy(nameBuf, target ? pet.trainer : pet.nick, sizeof(nameBuf) - 1);
  nameBuf[sizeof(nameBuf) - 1] = 0;
  nameLen = strlen(nameBuf);
  sfxPlay(SFX_MENU);
}

void renderKeyboard() {
  keyboardDirty=false;
  pocket::View v{gfx->getFramebuffer()};
  pages::keyboard(v,kbTarget?T(S_TRAINER_NAME):gLang==LANG_PL?"Imię":T(S_NAME),nameLen?nameBuf:"",KB_KEYS);
  flushStampedFrame();
}

void keyboardTap(int16_t x, int16_t y) {
  int i=pages::hit(x,y,30,pages::key);
  if(i<0) return;
  if (i == 28) {  // borrar
    sfxPlay(SFX_TAP);
    if (nameLen) nameBuf[--nameLen] = 0;
    keyboardDirty = true;
  } else if (i == 29) {  // OK
    if (kbTarget) {
      if (!trainerNameHasLetter(nameBuf)) {  // nick trenera obowiazkowy: min. 1 litera
        sfxPlay(SFX_DENY);
        return;
      }
      sfxPlay(SFX_TAP);
      pet.setTrainer(nameBuf);
    } else {
      sfxPlay(SFX_TAP);
      pet.rename(nameBuf);
    }
    kbOpen = false;
    cardDirty = true;
    markUiDirty();
    lockTouchBrief();
  } else if (nameLen < (kbTarget ? TRAINER_NAME_MAX : sizeof(nameBuf) - 1)) {
    sfxPlay(SFX_TAP);
    nameBuf[nameLen++] = KB_KEYS[i];
    nameBuf[nameLen] = 0;
    keyboardDirty = true;
  } else {
    sfxPlay(SFX_DENY);  // limit znakow
  }
}

// ---------- galeria pokedex ----------

#define GAL_CELL 74

// przebudowa tylko przy odswiezeniu siatki: dotyk czyta liste, ktora jest na ekranie
void rebuildGalleryIndex() {
  galleryIndex.build(pet, galleryRegion, (DexFilter)galleryFilter);
}

// dibuja una miniatura centrada en su celda; sil=true la pinta en tinta
void drawThumb(const uint8_t *b, int x, int y, int s, bool sil) {
  uint8_t w = b[0], h = b[1], n = b[2];
  const uint8_t *pal = b + 3;
  const uint8_t *d = pal + n * 2;
  int ox = x + (GAL_CELL - w * s) / 2;
  int oy = y + (GAL_CELL - h * s) / 2;
  for (int r = 0; r < h; r++) {
    for (int c = 0; c < w; c++) {
      uint8_t idx = d[r * w + c];
      if (idx == 0xFF) continue;
      uint16_t col = sil ? INK_K : (uint16_t)(pal[idx * 2] | (pal[idx * 2 + 1] << 8));
      gfx->fillRect(ox + c * s, oy + r * s, s, s, col);
    }
  }
}

void renderGallery() {
  if (galleryDetail) {  // vista detalle: se redibuja siempre (animada)
    pocket::View v{gfx->getFramebuffer()};
    pages::paper(v);
    const DexEntry &d = DEX_TBL[galleryDetail];
    bool reg = pet.isRegistered(galleryDetail);
    bool caught = pet.isCaught(galleryDetail);
    bool known = reg || caught;
    char head[24];
    snprintf(head, sizeof(head), "#%03d %s%s", NATIONAL_ID[galleryDetail],
             pet.isShinyRegistered(galleryDetail) ? "*" : "", known ? dexName(galleryDetail) : "???");
    pen.setTextColor(known ? d.accent : UI_INK);
    pages::heading(v,head);
    if (known) {
      char types[24];
      typeText(types, sizeof(types), d);
      pen.setTextColor(battleTypeColor(d.type1));
      pen.setTextSize(2);
      pen.setCursor(CX - strlen(types) * 6, 94);
      pen.print(types);
    }
    if (galleryPmd.loaded) {
      // animado y a color si se conoce; silueta estatica si no (estilo "?")
      drawPmdActM(galleryPmd, PMD_IDLE, CX, 300, known ? millis() : 0, true, !known, 6, false);
    } else {
      const uint8_t *t = thumbs.get(galleryDetail);
      if (t) drawThumb(t, CX - GAL_CELL, 135, 4, !known);
    }
    if (known) {
      drawMatchupRow(310, d, true);
      drawMatchupRow(330, d, false);
    }
    if (reg) {
      const char *mark = T(S_RAISED_MARK);
      pen.setTextColor(UI_BAR_OK);
      pen.setTextSize(2);
      pen.setCursor(CX - strlen(mark) * 6, caught ? 354 : 366);
      pen.print(mark);
    }
    if (caught) {
      const char *mark = T(S_CAUGHT_MARK);
      pen.setTextColor(UI_BAR_WARN);
      pen.setTextSize(2);
      pen.setCursor(CX - strlen(mark) * 6, reg ? 376 : 366);
      pen.print(mark);
    }
    pen.setTextColor(UI_INK);
    pen.setTextSize(2);
    pages::nav(v,false,false);
    flushStampedFrame();
    return;
  }
  if(!galleryDirty) return;
  galleryDirty=false;
  pocket::View v{gfx->getFramebuffer()};
  v.scene(false,true);
  char title[48];
  rebuildGalleryIndex();
  int count=galleryIndex.count(), np=galleryIndex.pages();
  if(galleryPage>=np) galleryPage=np-1;
  snprintf(title,sizeof title,"Pokédex   %d/%d",galleryPage+1,np);
  v.label(CX,35,206,21,title,pocket::gold);
  if(galleryRegion) snprintf(title,sizeof title,"%s   %u/%u",regions[galleryRegion-1].name,(unsigned)galleryIndex.known(),(unsigned)galleryIndex.total());
  else snprintf(title,sizeof title,T(S_RAISED_CAUGHT_FMT),pet.registeredCount(),pet.caughtCount());
  v.label(CX,61,265,15,title);
  const char *filters[DEXF_COUNT]={T(S_FILTER_ALL),T(S_RAISED_MARK),T(S_CAUGHT_MARK),"Shiny",gLang==LANG_PL?"Brakujące":T(S_FILTER_MISSING)};
  snprintf(title,sizeof title,"%s >",galleryRegion?regions[galleryRegion-1].name:gLang==LANG_PL?"Krainy":gLang==LANG_EN?"Regions":T(S_FILTER_ALL));
  v.button(pages::region,title,pocket::ice,17);
  snprintf(title,sizeof title,"%s >",galleryFilter?filters[galleryFilter]:gLang==LANG_PL?"Wszystkie":filters[0]);
  v.button(pages::filter,title,pocket::mint,17);
  for(int i=0;i<16;i++) {
    int id=galleryIndex.at(galleryPage*DexIndex::PAGE_SIZE+i);
    if(id<=0) break;
    auto r=pages::cell(i);
    bool known=pet.isRegistered(id)||pet.isCaught(id);
    v.panel(r,14,known?pocket::cream:pocket::ice);
    balls::portrait(v,thumbs.get(id),r.cx(),r.cy(),46,!known);
    if(pet.isShinyRegistered(id)) v.label(r.x+9,r.y+12,15,16,"*",pocket::ink);
    else if(pet.isCaught(id)&&!pet.isRegistered(id)) v.label(r.x+9,r.y+12,15,13,"C",pocket::ink);
  }
  if(!count) {
    v.panel({65,180,336,88},19,pocket::cream);
    v.label(CX,224,310,19,galleryFilter==DEXF_MISSING?(gLang==LANG_PL?"Masz już wszystkie!":T(S_DONE)):gLang==LANG_PL?"Spróbuj zmienić filtr":T(S_NO_CATCHES),pocket::ink);
  }
  pages::nav(v,galleryPage>0,galleryPage+1<np);
  flushStampedFrame();
}

void galleryTap(int16_t x, int16_t y) {
  if(galleryDetail) { closeGalleryDetail(); sfxPlay(SFX_TAP); return; }
  if(y<46 || pages::back.hit(x,y)) {
    galleryOpen=false;
    galleryPmd.unload();
    markUiDirty();
    lockTouchBrief();
    sfxPlay(SFX_TAP);
    return;
  }
  if(pages::left.hit(x,y) && galleryPage>0) { onSwipe(1); return; }
  if(pages::right.hit(x,y) && galleryPage+1<galleryIndex.pages()) { onSwipe(-1); return; }
  if(pages::region.hit(x,y) || pages::filter.hit(x,y)) {
    if(pages::region.hit(x,y)) galleryRegion=(galleryRegion+1)%GALLERY_REGION_COUNT;
    else galleryFilter=(galleryFilter+1)%DEXF_COUNT;
    galleryPage=0;
    galleryDirty=true;
    sfxPlay(SFX_TAP);
    return;
  }
  int index=pages::hit(x,y,16,pages::cell);
  if(index<0) return;
  int dex=galleryIndex.at(galleryPage*DexIndex::PAGE_SIZE+index);
  if(dex<=0) return;
  galleryDetail = dex;
  galleryPmd.load(dex, pet.isShinyRegistered(dex));
  sfxPlay(SFX_MENU);
  if (pet.isRegistered(dex) || pet.isCaught(dex)) speciesChirpPlay(dex);
}

void drawHeader(const char *name, uint16_t nameColor, const char *msg) {
  pen.setTextColor(nameColor);
  pen.setTextSize(3);
  pen.setCursor(CX - strlen(name) * 9, 52);
  pen.print(name);
  pen.setTextColor(inkColor());
  pen.setTextSize(2);
  pen.setCursor(CX - strlen(msg) * 6, 90);
  pen.print(msg);
}

// animacion de la ceremonia (10s): despedida = reverencia con corazones y se
// aleja caminando; escapada = se asusta y sale corriendo. Sustituye al idle.
void drawCeremony() {
  if (!pmd.loaded) { drawPet(); return; }  // respaldo si no hay sprite PMD
  uint32_t now = millis();
  float t = pet.ceremonyT();               // 0..1 a lo largo de los 10s
  bool panic = (pet.ceremony == CER_RUNAWAY);
  int x = CX, y = PET_GROUND;
  uint8_t act = PMD_IDLE;

  if (panic) {
    // final triste: penumbra azulada + lluvia
    for (int i = 0; i < 46; i++) {
      int rx = (i * 47 + now / 3) % 466;
      int ry = (i * 91 + now / 2) % 470;
      gfx->drawLine(rx, ry, rx - 3, ry + 12, C565(0x6a, 0x84, 0xb0));
    }
    bool fade = false;
    if (t < 0.30f) {                       // cabizbajo, temblando
      act = pmd.has(PMD_HURT) ? PMD_HURT : PMD_IDLE;
      x = CX + (int)(4 * sinf(now * 0.04f));
    } else {                               // se aleja despacio y se desvanece
      act = pmd.has(PMD_WALKL) ? PMD_WALKL : PMD_IDLE;
      if (act == PMD_IDLE) y -= pet_motion::hop(now, 14);
      x = CX - (int)(((t - 0.30f) / 0.70f) * (CX + 120));
      fade = (t > 0.6f) && ((now / 160) % 2 == 0);  // parpadea hacia la silueta
    }
    drawPmdAct(act, x, y, now, true, fade, 5);  // fade=silueta: se difumina al irse
    // lagrima cayendo del bicho
    if (t < 0.55f) {
      int ty = y - 150 + (int)((now / 6) % 40);
      gfx->fillRect(x + 6, ty, 3, 6, C565(0x9a, 0xc4, 0xe8));
    }
    return;
  }

  // despedida epica: halo dorado pulsante + chispas y corazones que ascienden
  int gcy = PET_GROUND - 96;
  for (int k = 0; k < 4; k++) {
    int r = 60 + k * 34 + (int)(10 * sinf(now * 0.02f));
    gfx->drawCircle(CX, gcy, r, C565(0xff, 0xdf, 0x8a));
  }
  for (int i = 0; i < 16; i++) {
    int px = (i * 71 + 28) % 466;
    int py = 410 - (int)((now / 8 + i * 70) % 360);   // suben y reaparecen abajo
    if (py < 30) continue;
    if (i % 4 == 0) drawMap(SPR_HEART, 32, px - 8, py - 8, 1, false);  // corazoncito
    else gfx->fillRect(px, py, 4, 4, (i % 2) ? C565(0xff, 0xe7, 0x9f) : C565(0xff, 0x9a, 0xc0));
  }

  if (t < 0.45f) {                         // reverencia / pose de despedida
    act = pmd.has(PMD_POSE) ? PMD_POSE : (pmd.has(PMD_NOD) ? PMD_NOD : PMD_IDLE);
  } else {                                 // se aleja por la derecha
    act = pmd.has(PMD_WALKR) ? PMD_WALKR : PMD_IDLE;
    if (act == PMD_IDLE) y -= pet_motion::hop(now, 14);
    x = CX + (int)(((t - 0.45f) / 0.55f) * (CX + 140));
  }
  drawPmdAct(act, x, y, now, true, false, 5);
  if (pet.showHeart())                     // corazon grande siguiendo al bicho
    drawMap(SPR_HEART, 32, x + 50, y - 190, 2, false);
}

// dialogo de decision (2 botones apilados): evolucionar/mantener o despedirse/quedaros
void drawChoiceDialog() {
  if (choiceKind == 3) {
    gfx->fillRoundRect(52, 96, 356, 350, 18, pocket::cream);
    gfx->drawRoundRect(52, 96, 356, 350, 18, UI_INK);
    pen.setTextColor(UI_INK);
    pen.setTextSize(2);
    const char *title = T(S_EVO_Q);
    pen.setCursor(CX - (int)strlen(title) * 6, 116);
    pen.print(title);
    uint8_t options = pet.evolutionOptionCount();
    for (uint8_t i = 0; i < options; i++) {
      int16_t target = pet.evolutionOption(i);
      int y = 158 + i * 45;
      gfx->fillRoundRect(82, y, 312, 36, 10, UI_BAR_OK);
      pen.setTextColor(UI_WHITE);
      const char *name = dexName(target);
      pen.setCursor(CX - (int)strlen(name) * 6, y + 11);
      pen.print(name);
    }
    gfx->fillRoundRect(114, 392, 238, 40, 14, pocket::ice);
    pen.setTextColor(UI_INK);
    const char *cancel = T(S_EVO_KEEP);
    pen.setCursor(CX - (int)strlen(cancel) * 6, 404);
    pen.print(cancel);
    return;
  }
  pocket::View v{gfx->getFramebuffer()};
  bool evolve=choiceKind==1;
  v.panel({73,156,320,188},22,pocket::ink);
  v.label(CX,182,302,20,T(evolve?S_EVO_Q:S_FAR_Q));
  v.button({93,206,280,52},T(evolve?S_EVO_TAP:S_FAR_GO),evolve?pocket::gold:0xfacf);
  v.button({93,268,280,52},T(evolve?S_EVO_KEEP:S_FAR_STAY),pocket::mint);
}

// boton-CTA rojo y grande para evolucionar (pulsa para llamar la atencion)
void drawEvolveButton() {
  uint32_t now = millis();
  int p = (int)(5 * sinf(now * 0.006f));  // late: -5..5
  int x = EVO_BTN_X - p, y = EVO_BTN_Y - p, w = EVO_BTN_W + 2 * p, h = EVO_BTN_H + 2 * p;
  gfx->fillRoundRect(x, y, w, h, 18, UI_BAR_BAD);
  gfx->drawRoundRect(x, y, w, h, 18, UI_WHITE);
  gfx->drawRoundRect(x + 2, y + 2, w - 4, h - 4, 16, UI_WHITE);
  pen.setTextColor(UI_WHITE);
  pen.setTextSize(3);
  const char *t = T(S_EVO_TAP);
  pen.setCursor(CX - (int)strlen(t) * 9, y + h / 2 - 11);
  pen.print(t);
}

// boton-CTA dorado de despedida: "<nombre> quiere decirte algo..."
void drawFarewellButton() {
  uint32_t now = millis();
  int p = (int)(4 * sinf(now * 0.005f));
  int x = FAR_BTN_X - p, y = FAR_BTN_Y - p, w = FAR_BTN_W + 2 * p, h = FAR_BTN_H + 2 * p;
  gfx->fillRoundRect(x, y, w, h, 16, UI_BAR_WARN);
  gfx->drawRoundRect(x, y, w, h, 16, UI_INK);
  char buf[52];
  const char *nm = pet.nick[0] ? pet.nick : dexName(pet.speciesId);
  snprintf(buf, sizeof(buf), T(S_FAREWELL_BTN), nm);
  pen.setTextColor(UI_INK);
  pen.setTextSize(2);
  pen.setCursor(CX - (int)strlen(buf) * 6, y + h / 2 - 8);
  pen.print(buf);
}

// boton-CTA sombrio de escapada por abandono: "<nombre> se siente abandonado..."
// (final triste: azul-gris oscuro, latido lento y apagado)
void drawRunawayButton() {
  uint32_t now = millis();
  int p = (int)(3 * sinf(now * 0.003f));
  int x = FAR_BTN_X - p, y = FAR_BTN_Y - p, w = FAR_BTN_W + 2 * p, h = FAR_BTN_H + 2 * p;
  gfx->fillRoundRect(x, y, w, h, 16, C565(0x3a, 0x44, 0x5a));
  gfx->drawRoundRect(x, y, w, h, 16, C565(0x70, 0x80, 0x98));
  char buf[52];
  const char *nm = pet.nick[0] ? pet.nick : dexName(pet.speciesId);
  snprintf(buf, sizeof(buf), T(S_RUNAWAY_BTN), nm);
  pen.setTextColor(C565(0xc8, 0xd2, 0xe0));
  pen.setTextSize(2);
  pen.setCursor(CX - (int)strlen(buf) * 6, y + h / 2 - 8);
  pen.print(buf);
}

// animacion epica de evolucion: halo radial + rayos giratorios + parpadeo del
// sprite acelerando + chispas que salen disparadas + fogonazo final
void drawEvolveFX(uint32_t now) {
  float t = pet.evolveT();          // 0..1
  int cx = CX, cy = PET_GROUND - 96;

  // halo radial que crece y pulsa
  int halo = 36 + (int)(t * 150) + (int)(8 * sinf(now * 0.02f));
  for (int k = 0; k < 4; k++) {
    int r = halo - k * 7;
    if (r > 0) gfx->drawCircle(cx, cy, r, UI_WHITE);
  }
  // rayos giratorios desde el centro del bicho
  float base = now * 0.004f;
  for (int i = 0; i < 12; i++) {
    float a = base + i * (float)(PI / 6);
    int len = 90 + (int)(70 * (0.5f + 0.5f * sinf(now * 0.012f + i)));
    gfx->drawLine(cx, cy, cx + (int)(cosf(a) * len), cy + (int)(sinf(a) * len), UI_WHITE);
  }
  // parpadeo entre la forma ANTERIOR y la NUEVA (siluetas), acelerando; al
  // final (t>0.9) se queda fija en la nueva para el fogonazo de revelado
  int period = 60 + (int)(220 * (1.0f - t));
  bool showOld = t < 0.9f && evoPmd.loaded && ((now / period) % 2) == 0;
  if (showOld) drawPmdActM(evoPmd, PMD_IDLE, cx, PET_GROUND, 0, true, true, 5, false);
  else drawPmdAct(PMD_IDLE, cx, PET_GROUND, 0, true, true, 5);
  // chispas que salen disparadas
  for (int i = 0; i < 10; i++) {
    float a = i * (float)(PI / 5) + t * 4.0f;
    int d = (int)((now / 14 + i * 33) % 200);
    int sx = cx + (int)(cosf(a) * d), sy = cy + (int)(sinf(a) * d);
    gfx->fillRect(sx - 2, sy - 2, 5, 5, (i & 1) ? C565(0xff, 0xe0, 0x70) : UI_WHITE);
  }
  // fogonazo final antes de revelar la forma nueva
  if (t > 0.9f) gfx->fillCircle(cx, cy, (int)(300 * (t - 0.9f) / 0.1f), UI_WHITE);
}

void drawPet() {
  if (pmd.loaded) {
    drawPetPMD();
    return;
  }
  if (mon.loaded) {
    drawPetSD();
    return;
  }
  int fi = flashIdxForDex(pet.speciesId);
  if (fi < 0) {
    // sin SD y sin sprite de flash: aviso claro de que faltan sprites
    pen.setTextColor(inkColor());
    pen.setTextSize(6);
    pen.setCursor(CX - 18, PET_CY - 80);
    pen.print("?");
    pen.setTextSize(2);
    const char *l1 = T(S_NO_SPRITES);
    pen.setCursor(CX - (int)strlen(l1) * 6, PET_CY - 4);
    pen.print(l1);
    const char *l2 = T(S_LOAD_SPRITES);
    pen.setCursor(CX - (int)strlen(l2) * 6, PET_CY + 20);
    pen.print(l2);
    return;
  }
  const Species &sp = SPECIES[fi];
  int s = sp.scale;
  int x = CX - 16 * s;
  int y = PET_CY - 16 * s;

  // animacion de evolucion: alterna la silueta de la forma anterior y la nueva
  if (pet.evolving()) {
    bool flash = (millis() / 300) % 2;
    int16_t showDex = (flash && pet.prevSpeciesId >= 0) ? pet.prevSpeciesId : pet.speciesId;
    int sfi = flashIdxForDex(showDex);
    if (sfi >= 0) {
      const Species &show = SPECIES[sfi];
      drawMap(show.sprite, SPRITE_H, CX - 16 * show.scale, PET_CY - 16 * show.scale, show.scale, flash);
    }
    return;
  }

  PetMood m = pet.mood();
  if (m == MOOD_HAPPY && (millis() / 500) % 2) y -= 6;  // saltito

  drawMap(sp.sprite, SPRITE_H, x, y, s, false);

  // expresiones superpuestas usando las anclas de la especie
  bool blink = (millis() % 3500 < 300);
  if (m == MOOD_SLEEPING || blink) {
    overlayEye(sp, x, y, s, sp.eyeColL);
    overlayEye(sp, x, y, s, sp.eyeColR);
  }
  if (m == MOOD_EATING) overlayMouth(sp, x, y, s, true);
  else if (m == MOOD_SAD) overlayMouth(sp, x, y, s, false);

  if (pet.showHeart()) drawMap(SPR_HEART, 32, x + 20 * s, y - 2 * s, 2, false);
}

// ---------- escena de bano ----------

void startBath() {
  if (pet.isEgg() || pet.sleeping || pet.ceremony || bathUntil) return;
  bathUntil = millis() + 3000;
  bathPending = true;
  sfxPlay(SFX_EVENT_SPARKLE);
  int cx = CX;
  for (auto &b : bubbles) {
    b.x = cx - 70 + random(140);
    b.y = 235 - random(115);
    b.r = 8 + random(16);
    b.ph = random(64);
  }
}

void drawBath() {
  if (!bathUntil) return;
  uint32_t now = millis();
  if (deadlineReached(now, bathUntil)) {
    bathUntil = 0;
    if (bathPending) {
      bathPending = false;
      pet.clean();
      // pose de alegria al quedar limpio
      if (pmd.has(PMD_POSE)) {
        beh.mode = 2;
        beh.act = PMD_POSE;
        beh.t0 = now;
        beh.until = now + pmdActTotalMs(pmd.acts[PMD_POSE]) * 2;
      }
    }
    return;
  }
  uint32_t left = bathUntil - now;
  if (left > 800) {
    // espuma: pompas meciendose y subiendo poco a poco
    float t = now / 220.0f;
    for (auto &b : bubbles) {
      int bx = b.x + (int)(sinf(t + b.ph) * 6);
      int by = b.y - (int)((3000 - left) / 90);
      gfx->fillCircle(bx, by, b.r, UI_WHITE);
      gfx->drawCircle(bx, by, b.r, 0x7E3D);
      gfx->fillCircle(bx - b.r / 3, by - b.r / 3, b.r / 4, UI_BG_DAY);
    }
  } else {
    // las pompas revientan: destellos
    for (int i = 0; i < 8; i++) {
      auto &b = bubbles[i];
      int sx = b.x + (i % 3) * 6 - 6, sy = b.y - 18;
      uint16_t col = (i % 2) ? UI_BAR_WARN : UI_WHITE;
      gfx->fillRect(sx - 6, sy - 1, 13, 3, col);
      gfx->fillRect(sx - 1, sy - 6, 3, 13, col);
    }
  }
}

// ---------- mascota PMD: comportamiento ----------

uint32_t pmdActTotalMs(const PmdAct &a) {
  uint32_t t = 0;
  for (uint8_t i = 0; i < a.frames; i++) t += a.ms[i];
  return t ? t : 100;
}

uint8_t pmdFrameAt(const PmdAct &a, uint32_t t, bool loop) {
  uint32_t total = pmdActTotalMs(a);
  if (!loop && t >= total) return a.frames - 1;
  t %= total;
  uint8_t i = 0;
  while (t >= a.ms[i]) {
    t -= a.ms[i];
    i = (i + 1) % a.frames;
  }
  return i;
}

// dibuja una accion anclada por la base (centro-x, suelo) y devuelve su escala
// dibuja una accion de un PmdMon concreto (m); drawPmdAct usa el global pmd
void drawPmdActM(PmdMon &m, uint8_t actId, int cx, int groundY, uint32_t t, bool loop, bool sil, uint8_t maxS, uint8_t hat) {
  const PmdAct &a = m.acts[actId];
  if (!a.frames) return;
  uint8_t sBase = m.acts[PMD_IDLE].h ? 170 / m.acts[PMD_IDLE].h : 5;
  if (sBase < 2) sBase = 2;
  if (sBase > maxS) sBase = maxS;
  uint8_t s = sBase;
  while (s > 2 && a.h * s > 250) s--;  // acciones con frame grande (ataque)
  uint8_t fi = pmdFrameAt(a, t, loop);
  const uint8_t *fr = a.data + (uint32_t)fi * a.w * a.h;
  // anclar por los pies (a.base), no por el alto del lienzo: asi las acciones
  // con padding distinto (Hurt, Eat...) quedan todas a la misma altura de suelo
  int x0 = cx - a.w * s / 2, y0 = groundY - (a.base ? a.base : a.h) * s;
  for (int r = 0; r < a.h; r++) {
    const uint8_t *row = fr + r * a.w;
    for (int c = 0; c < a.w; c++) {
      uint8_t idx = row[c];
      if (idx == 0xFF) continue;
      gfx->fillRect(x0 + c * s, y0 + r * s, s, s, sil ? INK_K : m.pal[idx]);
    }
  }
  if (hat && !sil) {
    HeadAnchor ha = findHeadAnchor(fr, a.w, a.h);
    const uint8_t extra = hat >> 3;
    hat &= 7;
    if (ha.valid && extra)
      pocket::View{gfx->getFramebuffer()}.companion(extra, x0 + ha.centerX2 * s / 2, y0 + ha.topRow * s, ha.width * s,
                                                    {x0, y0 + ha.topRow * s, a.w * s, groundY - y0 - ha.topRow * s}, 78);
    if (ha.valid && hat) {
      const auto &art=hatArt(hat);
      int px=min(4,hatPixelSize(ha.width,s));
      pocket::View{gfx->getFramebuffer()}.drawAccessory(hat,x0+ha.centerX2*s/2,
          y0+ha.topRow*s-(art.height-art.sink)*px,px);
    }
  }
}
void drawPmdAct(uint8_t actId, int cx, int groundY, uint32_t t, bool loop, bool sil, uint8_t maxS) {
  drawPmdActM(pmd, actId, cx, groundY, t, loop, sil, maxS, pet.look());
}

// elige el siguiente capricho del bicho cuando esta contento
void behNext() {
  uint32_t now = millis();
  beh.t0 = now;
  int r = random(100);
  uint8_t walkChance = (currentDayPhase() == 3) ? 10 : 35;
  if (r < walkChance) {
    beh.mode = 1;  // paseo
    beh.targetX = 150 + random(176);
    beh.until = now + 15000;
  } else if (r < 60) {
    // gesto aleatorio entre los disponibles
    // (Hop fuera: salta demasiado alto; Sit fuera: mira hacia atras)
    static const uint8_t flair[] = { PMD_POSE, PMD_NOD, PMD_BREATH };
    uint8_t pick[3], n = 0;
    for (uint8_t f : flair)
      if (pmd.has(f)) pick[n++] = f;
    if (n) {
      beh.mode = 2;
      beh.act = pick[random(n)];
      beh.until = now + pmdActTotalMs(pmd.acts[beh.act]);
      return;
    }
    beh.mode = 0;
    beh.until = now + 2000 + random(3000);
  } else {
    beh.mode = 0;  // mirar al frente
    beh.until = now + 2000 + random(3000);
  }
}

void drawPetPMD() {
  uint32_t now = millis();

  if (pet.evolving()) {
    drawEvolveFX(now);
    return;
  }
  if (evoPmd.loaded) evoPmd.unload();  // termino la evolucion: libera la forma anterior

  PetMood m = pet.mood();
  uint8_t act;
  bool loop = true;
  int lift = 0, shrink = 0;
  if (m == MOOD_SLEEPING) {
    act = pmd.has(PMD_SLEEP) ? PMD_SLEEP : PMD_IDLE;
    beh.mode = 0;
    if (act == PMD_IDLE) shrink = pet_motion::breath(now);
  } else if (m == MOOD_EATING && pmd.has(PMD_EAT)) {
    act = PMD_EAT;
    beh.t0 = 0;
  } else if (m == MOOD_SAD && pmd.has(PMD_HURT)) {
    act = PMD_HURT;
  } else {
    // contento: el planificador decide (idle / paseo / gesto)
    if (deadlineReached(now, beh.until)) behNext();
    if (beh.mode == 1) {
      float d = beh.targetX - beh.x;
      if (fabsf(d) < 4) {
        behNext();
        act = PMD_IDLE;
      } else {
        beh.x += (d > 0 ? 3.0f : -3.0f);
        act = (d > 0) ? PMD_WALKR : PMD_WALKL;
        if (!pmd.has(act)) lift = pet_motion::hop(now - beh.t0, 12);
      }
    } else {
      act = (beh.mode == 2) ? beh.act : PMD_IDLE;
      loop = false;
    }
    if (!pmd.has(act)) act = PMD_IDLE;
  }

  const PmdAct &a=pmd.acts[act];
  if (!a.frames) return;
  const bool still = m == MOOD_SLEEPING && act == PMD_IDLE;
  const uint8_t *frame=a.data+(still?0:pmdFrameAt(a,now-beh.t0,loop || act==PMD_IDLE))*a.w*a.h;
  int x=CX+((int)beh.x-CX)/6;
  drawPetClip(pocket::View{gfx->getFramebuffer()},act,frame,x,246-lift,132-shrink,120-shrink);

  if (pet.showHeart()) drawMap(SPR_HEART, 32, x+25, 99, 1, false);
}

// sprite animado desde la SD: zoom entero por pixel, frames a su ritmo
void drawPetSD() {
  int s = mon.scale;
  int w = mon.w * s, h = mon.h * s;
  int x = CX - w / 2;
  int y = PET_CY - h / 2;

  bool sil = false;
  if (pet.evolving()) {
    sil = (millis() / 300) % 2;
  } else if (pet.mood() == MOOD_HAPPY && (millis() / 500) % 2) {
    y -= 6;  // saltito
  }

  uint16_t fm = mon.frameMs ? mon.frameMs : 100;
  uint16_t fi = pet.sleeping ? 0 : (millis() / fm) % mon.frames;
  const uint8_t *fr = mon.data + (uint32_t)fi * mon.w * mon.h;
  for (int r = 0; r < mon.h; r++) {
    const uint8_t *row = fr + r * mon.w;
    for (int c = 0; c < mon.w; c++) {
      uint8_t idx = row[c];
      if (idx == 0xFF) continue;
      gfx->fillRect(x + c * s, y + r * s, s, s, sil ? INK_K : mon.pal[idx]);
    }
  }

  // emotes en vez de expresiones (los sprites importados no tienen anclas)
  if (pet.showHeart()) drawMap(SPR_HEART, 32, x + w - 30, y - 50, 2, false);
}

// ojo cerrado: borra el ojo 3x4 y dibuja el parpado
void overlayEye(const Species &sp, int x, int y, int s, int col) {
  gfx->fillRect(x + col * s, y + sp.eyeRow * s, 3 * s, 4 * s, sp.bodyColor);
  gfx->fillRect(x + col * s, y + (sp.eyeRow + 2) * s, 3 * s, s, INK_K);
}

// borra la sonrisa base y pinta boca abierta (comer) o ceno (triste)
void overlayMouth(const Species &sp, int x, int y, int s, bool open) {
  int mc = sp.mouthCol, mr = sp.mouthRow;
  gfx->fillRect(x + (mc - 3) * s, y + mr * s, 7 * s, 2 * s, sp.bodyColor);
  if (open) {
    gfx->fillRect(x + (mc - 2) * s, y + mr * s, 5 * s, 2 * s, INK_K);
  } else {
    gfx->fillRect(x + (mc - 2) * s, y + mr * s, 5 * s, s, INK_K);
    gfx->fillRect(x + (mc - 3) * s, y + (mr + 1) * s, s, s, INK_K);
    gfx->fillRect(x + (mc + 3) * s, y + (mr + 1) * s, s, s, INK_K);
  }
}

void drawPoops() {
  for (int i = 0; i < pet.poops; i++) {
    drawMap(SPR_POOP, 32, 50 + i * 32, 228, 1, false);
  }
}

const char *eggMsg() {
  switch (pet.eggCracks()) {
    case 0: return T(S_EGG_TOUCH);
    case 1: return T(S_EGG_MOVES);
    default: return T(S_EGG_ALMOST);
  }
}

const char *statusMsg() {
  if (pet.evolving()) return T(S_EVOLVING);
  if (bathUntil) return "Splish splash!";  // onomatopeya universal
  if (pet.sleeping) return "Zzz...";
  if (pet.eating()) return T(S_EATING);
  if (pet.showHeart()) return T(S_LIKES);
  if (pet.fullness < 25) return T(S_HUNGRY);
  if (pet.hygiene < 25) return T(S_NEEDS_BATH);
  if (pet.energy < 25) return T(S_EXHAUSTED);
  if (pet.joy < 25) return T(S_SAD);
  if (pet.weight > 60) return T(S_CHUBBY);
  if (pet.shiny && pet.ageMinutes < 15) return T(S_IS_SHINY);
  return T(S_HAPPY);
}

// dibuja un mapa de n x n pixeles escalado; silhouette=true lo pinta en tinta
void drawMap(const char *const *map, int n, int x, int y, int s, bool silhouette) {
  for (int r = 0; r < n; r++) {
    for (int c = 0; c < n; c++) {
      char ch = map[r][c];
      if (ch == '.') continue;
      gfx->fillRect(x + c * s, y + r * s, s, s, silhouette ? INK_K : spriteColor(ch));
    }
  }
}
