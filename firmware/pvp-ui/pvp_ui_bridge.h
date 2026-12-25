#pragma once

// What the PvP renderers use from TamaPoke.ino (firmware only). Every symbol below has external
// linkage in the sketch today (spec A.5); nothing here may be made `static` there.
// If the sketch build refuses to link them, fall back to a context struct passed from setup().

#include <Arduino.h>
#include "Arduino_GFX_Library.h"

#include "battle_anim.h"
#include "audio.h"  // sfxPlay, SFX_*, speciesChirpPlay
#include "dex.h"    // DexEntry, DEX_TBL
#include "i18n.h"   // T(), S_*, gLang
#include "pet.h"    // Pet, trainer stats, history, badges
#include "pvp_strings.h"  // TP(), PVP_S_*
#include "sdmon.h"  // PmdMon, PMD_IDLE, thumbs

extern Arduino_Canvas *gfx;        // framebuffer; drawing ends with flushStampedFrame()
extern PmdMon pmd;                 // own sprite (main screen); reused on the battle screen
extern PmdMon wildPmd;             // rival sprite slot of the PvE battle; PvP loads the rival here
extern battle_anim::Round battleAnim;  // blows of the last round
extern Pet pet;                    // pet.trainer, pet.trainerStats, pet.pvpHistory, pet.pvpBadges
extern bool cardDirty;             // request a redraw of the card
extern bool cardOpen;
extern uint8_t cardPage;
extern bool screenOff;             // wake: screenOff = false + lastInteract = now
extern uint32_t lastInteract;
extern uint16_t stepsToEncounter;  // 0 = not drawn yet
extern bool stepEncounterPending;

void lockTouchBrief(uint16_t ms);  // defined with a default argument in the sketch; always pass ms
void flushStampedFrame();          // watermark + gfx->flush(); the last call of every frame

// Scene and sprite drawing of the sketch (external linkage, same signatures as in TamaPoke.ino).
void drawGameScene();  // habitat background (day/night)
int sceneHour();
void drawPmdAct(uint8_t actId, int cx, int groundY, uint32_t t, bool loop, bool sil, uint8_t maxS);
void drawBattleMon(PmdMon &m, int dex, battle_anim::Side side, int x, int ground, int w, int h, uint8_t hat, int ceiling);
void drawPmdActM(PmdMon &m, uint8_t actId, int cx, int groundY, uint32_t t, bool loop, bool sil, uint8_t maxS, uint8_t hat);
void drawThumb(const uint8_t *b, int x, int y, int s, bool sil);
int drawTypeChips(int x, int y, const DexEntry &d, bool alignRight);  // returns the left x of the chips
const char *battleTypeName(uint8_t type);
uint16_t battleTypeColor(uint8_t type);
