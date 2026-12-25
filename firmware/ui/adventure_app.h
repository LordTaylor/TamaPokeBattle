#pragma once
#include "adventure_ui.h"
#include "party.h"
#include "raid.h"
#include "east_blue_ui.h"
east::Voyage voyage;

// Karta "Przygoda" i ekran wspolnej gry. Wlaczany raz, z TamaPoke.ino: korzysta z jego stanu ekranu.
Adventure adventure(backupNvs, pet);
Party party(exchangeRadio);

enum AdvMode : uint8_t { ADV_HUB, ADV_TRAVEL, ADV_EGG, ADV_HATCHED, ADV_LEAGUE, ADV_LEADER, ADV_ALBUM, ADV_GOALS, ADV_TOGETHER, ADV_EAST };
constexpr uint8_t ADV_PAGE = 12;
AdvMode advMode = ADV_HUB;
uint8_t advRegion = 0, advLeader = 0, advPage = 0;
WorldText advNotice = W_COUNT;
PetSlot advHatched = {};
WorldText advHatchedAt = W_COUNT;

int8_t leagueFight = -1;       // trwa walka z tym wyzwaniem
uint8_t leagueRound = 0;
bool leagueFirstWin = false;
BagItem battleLoot = BAG_COUNT;
uint8_t battleBall = BAG_COUNT;  // BAG_COUNT = zwykla, zawsze za darmo
constexpr pocket::Rect ballChoice{113,317,240,38};
bool bagExtra = false;           // druga strona plecaka
WorldText bagHint = W_AUTO_BALL;

bool partyRewarded = false, partyPlain = false;
uint32_t partyDrawn = 0;

void advReset() {
  advMode = ADV_HUB;
  advNotice = W_COUNT;
}

void openAdventure(AdvMode mode = ADV_HUB) {
  advReset();
  advMode = mode;
  cardOpen = cardDirty = true;
  cardPage = ADV_PAGE;
}

int16_t rollWild() {
  return encounter::pick(adventure.context(pet.lastSeenEpoch, currentDayPhase()), random(10000000), (uint8_t)random(100), (uint8_t)random(100));
}
bool rollShiny() { return random(4096) < adventure.shinyChance(); }

static bool dexKnown(int16_t dex) { return pet.isCaught(dex) || pet.isRegistered(dex); }

static void rollEgg(uint8_t tier) {
  const uint8_t genes[3] = { (uint8_t)random(21), (uint8_t)random(21), (uint8_t)random(21) };
  const bool ok = adventure.startEgg(tier, pokebox_transfer::freshUid(petTeam, pokebox), random(10000000), (uint8_t)random(100), rollShiny(), genes);
  sfxPlay(ok ? SFX_ITEM_USE : SFX_DENY);
}

static void hatchEgg() {
  const auto where = adventure.hatch(petTeam, pokebox, advHatched);
  if (where == Adventure::HATCH_NO_ROOM || where == Adventure::HATCH_NOT_READY) {
    advNotice = W_NO_ROOM;
    sfxPlay(SFX_DENY);
    return;
  }
  advHatchedAt = where == Adventure::HATCH_TEAM ? W_IN_TEAM : W_IN_BOX;
  advMode = ADV_HATCHED;
  galleryDirty = true;
  sfxPlay(SFX_CATCH_OK);
}

// ---------- rysowanie ----------

static void renderTravel(pocket::View &v) {
  advui::TravelView t = {};
  t.region = advRegion;
  t.everywhere = !advRegion;
  t.current = advRegion == adventure.region();
  for (int16_t dex = 1; dex <= PET_COUNT; dex++)
    if (inRegion(dex, advRegion)) t.total++, t.found += dexKnown(dex);
  t.weather = encounter::weatherAt(pet.lastSeenEpoch, advRegion);
  t.chain = adventure.chain().count;
  t.chainName = dexName(adventure.chain().species);
  if (!stepEncounterPending && !stepsToEncounter) stepsToEncounter = stepEncounterGoal((uint8_t)random(100));
  t.steps = stepEncounterPending ? 0 : stepsToEncounter;
  int16_t dex[3];
  encounter::samples(advRegion, dex);
  for (int i = 0; i < 3; i++) t.thumbs[i] = thumbs.get(dex[i]), t.known[i] = dexKnown(dex[i]);
  advui::drawTravel(v, t);
}

static void renderAlbum(pocket::View &v) {
  const int count = adventure.albumCount(), total = count ? (count + 3) / 4 : 1;
  if (advPage >= total) advPage = 0;
  advui::AlbumLine lines[4] = {};
  int n = 0;
  for (int i = advPage * 4; i < count && n < 4; i++, n++) {
    const AlbumEvent &e = adventure.albumAt((uint8_t)i);
    advui::AlbumLine &line = lines[n];
    line.kind = W(advui::albumText(e.kind));
    if (e.kind == ALBUM_BADGE || e.kind == ALBUM_CHAMPION) line.what = league::challenge((uint8_t)e.species).name;
    else if (e.kind == ALBUM_GOAL) line.what = W(advui::goalText((Goal)(e.species < GOAL_COUNT ? e.species : 0)));
    else if (e.kind == ALBUM_GIFT) line.what = advui::itemName((BagItem)e.species);
    else {
      line.what = dexName(e.species);
      line.thumb = thumbs.get(e.species);
    }
    if (e.day) {
      const time_t at = (time_t)e.day * 86400;
      struct tm d;
      gmtime_r(&at, &d);
      snprintf(line.date, sizeof line.date, "%02d.%02d", d.tm_mday, d.tm_mon + 1);
    }
  }
  advui::drawAlbum(v, lines, n, advPage, total);
}

// Keep the current active pet. New companions enter only an empty reserve slot.
static bool eastOwned(int id) {
  auto same=[id](int n){ return n==id || (id==EAST_FIRST+east::chopper && eastPet(n) && n>id); };
  if (same(pet.speciesId)) return true;
  for (int i=0;i<TEAM_SIZE;++i) if (petTeam.occupied(i) && same(petTeam.slot(i).speciesId)) return true;
  return false;
}
static const char *eastTeamLabel() {
  const bool pl=gLang==LANG_PL;
  if (eastOwned(EAST_FIRST+voyage.hero)) return pl?"W drużynie":"On team";
  if (petTeam.firstFree()<0) return pl?"Brak miejsca":"Team full";
  return pl?"Do drużyny":"Add to team";
}
// Every duel costs the active pet the same energy as a wild battle.
static bool eastDuelPaid() {
  if (pet.isEgg()) return true;  // nobody to tire yet
  if (pet.sleeping && pet.restedForWildBattle()) pet.toggleLight();  // a rested pet wakes up for it
  if (pet.spendWildBattleEnergy()) return true;
  advNotice = W_TOO_TIRED;
  sfxPlay(SFX_DENY);
  return false;
}
static void eastAdventureTap(int x,int y) {
  if (voyage.mode==east::Pick) {
    if (east::recruit.hit(x,y)) {
      int id=EAST_FIRST+voyage.hero;
      const int freeSlot=petTeam.firstFree();
      if (freeSlot<0 || petTeam.journalPending() || eastOwned(id)) { sfxPlay(SFX_DENY); return; }
      auto slot=makeFreshSlot(id,false,false,pokebox_transfer::freshUid(petTeam,pokebox),random(21),random(21),random(21));
      const bool joined=petTeam.put(freeSlot,slot);
      if (joined) pokebox_transfer::noteEastOwned(pet,petTeam,pokebox);
      sfxPlay(joined?SFX_HATCH:SFX_DENY);
      return;
    }
    if (east::duel.hit(x,y)) { if (eastDuelPaid()) voyage.advance(); return; }
    if (y>=east::go.y) return;
  }
  const bool nextDuel = voyage.mode==east::Result && !voyage.complete() && east::go.hit(x,y);
  if (nextDuel && !eastDuelPaid()) return;
  east::tap(voyage,x,y,random(100),millis());
}
void renderCardAdventure() {
  pocket::View v{gfx->getFramebuffer()};
  switch (advMode) {
    case ADV_EAST:
      east::draw(v, voyage, millis(), false, eastTeamLabel());
      if (advNotice != W_COUNT) {
        v.panel({73, 134, 320, 32}, 15, pocket::ink);
        v.label(CX, 150, 300, 18, W(advNotice), pocket::gold);
      }
      break;
    case ADV_TRAVEL: renderTravel(v); break;
    case ADV_EGG:
      if (!adventure.eggPresent()) advui::drawEggPick(v);
      else advui::drawEgg(v, adventure.stepsLeft(), Adventure::goalOf(adventure.incubated().tier));
      if (advNotice != W_COUNT) {
        v.panel({73, 84, 320, 32}, 15, pocket::ink);
        v.label(CX, 100, 300, 18, W(advNotice), pocket::gold);
      }
      break;
    case ADV_HATCHED:
      advui::drawHatched(v, thumbs.get(advHatched.speciesId), dexName(advHatched.speciesId), advHatched.flags & SLOT_FLAG_SHINY, advHatchedAt);
      break;
    case ADV_LEAGUE: advui::drawLeague(v, adventure.stats().badges); break;
    case ADV_LEADER: {
      const auto &c = league::challenge(advLeader);
      const uint8_t *faces[league::TEAM_MAX] = {};
      for (int i = 0; i < league::teamSize(c); i++) faces[i] = thumbs.get(c.team[i]);
      advui::drawLeader(v, advLeader, adventure.stats().badges, league::levelFor(pet.level(), c), faces,
                        pocket::moveName(c.type, battleTypeName(c.type)), pocket::moveName(c.useful, battleTypeName(c.useful)));
      break;
    }
    case ADV_ALBUM: renderAlbum(v); break;
    case ADV_GOALS: advui::drawGoals(v, adventure, advPage % ((GOAL_COUNT + 3) / 4)); break;
    case ADV_TOGETHER: advui::drawTogether(v, advNotice == W_COUNT ? nullptr : W(advNotice)); break;
    default: advui::drawHub(v, adventure.eggReady());
  }
}

// ---------- dotyk ----------

// Strzalki i przeciagniecie: na podstronach zmieniaja ich zawartosc, na glownej karte
bool adventureStep(int by) {
  if (advMode == ADV_HUB) return false;
  if (advMode == ADV_EAST) voyage.select(by);
  else if (advMode == ADV_TRAVEL) advRegion = (uint8_t)((advRegion + by + AREA_COUNT + 1) % (AREA_COUNT + 1));
  else if (advMode == ADV_LEADER) advLeader = (uint8_t)((advLeader + by + league::CHALLENGES) % league::CHALLENGES);
  else if (advMode == ADV_ALBUM || advMode == ADV_GOALS) {
    const int count = advMode == ADV_GOALS ? GOAL_COUNT : adventure.albumCount();
    const int total = count ? (count + 3) / 4 : 1;
    advPage = (uint8_t)((advPage + by + total) % total);
  }
  cardDirty = true;
  sfxPlay(SFX_MENU);
  return true;
}

bool adventureBack() {
  if (advMode == ADV_HUB) return false;
  if (advMode == ADV_EAST && voyage.mode != east::Pick) {
    // Between duels the voyage waits on the roster: the pet can sleep, or a character can join the team.
    if (voyage.mode == east::Result) voyage.pause();
    else voyage = {};
    advNotice = W_COUNT;
    cardDirty = true;
    return true;
  }
  advMode = advMode == ADV_LEADER ? ADV_LEAGUE : advMode == ADV_HATCHED ? ADV_EGG : ADV_HUB;
  advNotice = W_COUNT;
  cardDirty = true;
  return true;
}

static bool togetherBlocked() {
  return pet.isEgg() || pet.ceremony || pvpAppActive() || pvpAppRadioOn() || battleOpen || wildPromptUntil || exchangeGame.active() || exchangeGame.pending();
}

static void startParty(bool raid) {
  bool ok = false;
  partyRewarded = false;
  partyPlain = false;
  partyDrawn = 0;  // pierwszy obraz sesji zawsze, takze gdy karta zdazyla zgasic cardDirty
  if (raid && !togetherBlocked() && !pet.sleeping) {
    const RaidMember me = { pet.speciesId, pet.level(), pet.shiny, pet.atkStat(), pet.defStat(), pet.speStat() };
    ok = party.beginRaid(me, pet.trainer, esp_random(), millis());
  } else if (!raid && !togetherBlocked()) {
    if (!adventure.giftAvailable(pet.lastSeenEpoch / 86400UL)) advNotice = W_GIFT_USED;
    else ok = party.beginGift((BagItem)random(BAG_COUNT), pet.trainer, esp_random(), millis());
  }
  if (ok) advNotice = W_COUNT;
  else if (advNotice == W_COUNT) advNotice = W_NOT_NOW;
  sfxPlay(ok ? SFX_MENU : SFX_DENY);
}

void startLeagueBattle(uint8_t i);

void adventureTap(int16_t x, int16_t y) {
  cardDirty = true;
  advNotice = W_COUNT;
  lockTouchBrief();
  switch (advMode) {
    case ADV_EAST: eastAdventureTap(x,y); return;
    case ADV_HUB: {
      static const AdvMode target[6] = { ADV_TRAVEL, ADV_EGG, ADV_LEAGUE, ADV_ALBUM, ADV_TOGETHER, ADV_EAST };
      const int i = pages::hit(x, y, 6, [](int at) { return advui::hub[at]; });
      if (i >= 0) {
        advMode = target[i];
        if (advMode == ADV_EAST && voyage.mode == east::Fight) voyage = {};
        advRegion = adventure.region();
        advPage = 0;
        sfxPlay(SFX_MENU);
      }
      return;
    }
    case ADV_TRAVEL:
      if (advui::mainButton.hit(x, y)) sfxPlay(adventure.travelTo(advRegion) ? SFX_EXPEDITION_START : SFX_DENY);
      return;
    case ADV_EGG:
      if (!adventure.eggPresent()) {
        const int i = pages::hit(x, y, 3, advui::egg);
        if (i >= 0) rollEgg((uint8_t)i);
      } else if (adventure.eggReady() && advui::mainButton.hit(x, y)) hatchEgg();
      return;
    case ADV_HATCHED:
      if (advui::mainButton.hit(x, y)) advMode = ADV_EGG;
      return;
    case ADV_LEAGUE: {
      const int i = pages::hit(x, y, league::CHALLENGES, advui::badge);
      if (i >= 0) {
        advLeader = (uint8_t)i;
        advMode = ADV_LEADER;
        sfxPlay(SFX_TAP);
      }
      return;
    }
    case ADV_LEADER:
      if (!advui::mainButton.hit(x, y)) return;
      if (league::unlocked(adventure.stats().badges, advLeader)) startLeagueBattle(advLeader);
      else sfxPlay(SFX_DENY);
      return;
    case ADV_ALBUM: case ADV_GOALS:
      if (advui::halves[0].hit(x, y)) adventureStep(1);
      else if (advui::halves[1].hit(x, y)) {
        advMode = advMode == ADV_ALBUM ? ADV_GOALS : ADV_ALBUM;
        advPage = 0;
        sfxPlay(SFX_TAP);
      }
      return;
    case ADV_TOGETHER:
      if (advui::hub[0].hit(x, y)) startParty(true);
      else if (advui::hub[1].hit(x, y)) startParty(false);
      return;
  }
}

// ---------- wspolna gra ----------

static const char *partyMessage() {
  switch (party.state()) {
    case Party::Search: return W(W_SEARCHING);
    case Party::Offer: return W(advNotice == W_BAG_FULL ? W_BAG_FULL : W_COMPARE);
    case Party::Ready: return W(W_WAITING);
    case Party::Cancel: return W(W_CANCELLED);
    case Party::Lost: return W(W_LOST);
    case Party::Update: return W(W_UPDATE);
    case Party::Done:
      if (party.kind() == Party::GIFT) return W(W_A_GIFT);
      return W(party.view().outcome == RAID_WON ? W_RAID_WON : W_RAID_LOST);
    default: return "";
  }
}

static void renderRaidFight(pocket::View &v) {
  const RaidView &r = party.view();
  const uint8_t me = party.me(), other = 1 - me;
  v.scene(true);
  if (!r.turn) {
    v.label(CX, 200, 300, 22, W(W_WAITING), pocket::ink);
    return;
  }
  char types[36];
  typeText(types, sizeof types, DEX_TBL[pet.speciesId]);
  v.fighter(133, pet.nick[0] ? pet.nick : dexName(pet.speciesId), party.mine().level, r.hp[me], r.max[me], types, false);
  typeText(types, sizeof types, DEX_TBL[r.boss]);
  v.fighter(333, dexName(r.boss), r.bossLevel, r.bossHp, r.bossMax, types, pet.isCaught(r.boss));
  drawBattlePair(r.boss);
  balls::portrait(v, thumbs.get(party.theirs().species), CX, 146, 38);
  v.meter(CX, 168, 62, r.hp[other], r.max[other], pocket::mint);

  BattleRuntime run = {};
  run.player = Raid::statsOf(party.mine());
  run.enemy.type1 = DEX_TBL[r.boss].type1;
  run.enemy.type2 = DEX_TBL[r.boss].type2;
  run.round = r.turn - 1;
  run.restUsesLeft = r.rests[me];
  char message[48];
  if (party.partnerSilent(millis())) snprintf(message, sizeof message, "%s", W(W_SEARCHING));
  else if (!r.hp[me]) snprintf(message, sizeof message, "%s", W(W_KO));
  else if (party.acted()) snprintf(message, sizeof message, "%s", W(W_WAITING));
  else if (r.turn > 1) snprintf(message, sizeof message, "%s  %u + %u", W(W_YOUR_MOVE), r.dealt[me], r.dealt[other]);
  else snprintf(message, sizeof message, "%s", W(W_YOUR_MOVE));
  v.battleControls(run, partyPlain, battleTypeName(battleTypeMove(run.player, 0)), battleTypeName(battleTypeMove(run.player, 1)),
                   message, r.taken[me]);
}

static void renderPartyTable(pocket::View &v) {
  const bool gift = party.kind() == Party::GIFT;
  v.scene(false, true);
  pages::heading(v, W(gift ? W_A_GIFT : W_A_RAID));
  char s[48];
  if (party.paired()) {
    snprintf(s, sizeof s, W(W_CODE_FMT), party.code());
    v.label(CX, 91, 300, 24, s, pocket::gold);
    for (int i = 0; i < 2; i++) {
      const int x = i ? 322 : 144;
      v.panel({x - 78, 112, 156, 150}, 20, pocket::cream);
      if (gift) {
        const BagItem item = i ? party.gift() : party.ownGift();
        v.label(x, 134, 140, 17, W(i ? W_GET : W_GIVE), pocket::track);
        if (item < BAG_COUNT) {
          advui::itemIcon(v, item, x, 180);
          v.label(x, 224, 144, 17, advui::itemName(item), pocket::ink);
        }
      } else {
        const RaidMember &m = i ? party.theirs() : party.mine();
        v.label(x, 132, 140, 17, i ? (party.partner()[0] ? party.partner() : "?") : pet.trainer, pocket::track);
        if (!m.species) continue;
        balls::portrait(v, thumbs.get(m.species), x, 184, 78);
        v.label(x, 243, 144, 17, dexName(m.species), pocket::ink);
      }
    }
  } else {
    balls::ball(v, CX, 180, 46, 0xf228, true);
    v.label(CX, 258, 340, 18, W(W_BOTH_PICK));
  }
  v.label(CX, 300, 340, 21, partyMessage(), pocket::gold);
  if (party.state() == Party::Offer && party.offerKnown()) v.button(balls::accept, W(W_READY), pocket::mint);
  v.button(balls::cancel, party.state() < Party::Done ? T(S_NO) : "OK", pocket::ice);
}

static void renderParty() {
  pocket::View v{gfx->getFramebuffer()};
  if (party.state() == Party::Play) renderRaidFight(v);
  else renderPartyTable(v);
  flushStampedFrame();
}

void leaveParty() {
  party.close();
  wildPmd.unload();
  cardDirty = true;
  lockTouchBrief();
}

void partyTap(int16_t x, int16_t y) {
  cardDirty = true;
  if (party.state() == Party::Play) {
    BattleAction action;
    const RaidView &r = party.view();
    if (pocket::escape.hit(x, y)) {
      leaveParty();
      sfxPlay(SFX_TAP);
    } else if (pocket::menu.hit(x, y)) {
      partyPlain = !partyPlain;
      sfxPlay(SFX_MENU);
    } else if (pocket::actionAt(Raid::statsOf(party.mine()), partyPlain, x, y, action) && r.hp[party.me()] && !party.acted() &&
               (action != BATTLE_REST || r.rests[party.me()])) {
      party.act(action, millis());
      sfxPlay(SFX_PLAY);
    }
    return;
  }
  if (party.state() == Party::Offer && party.offerKnown() && balls::accept.hit(x, y)) {
    if (party.kind() == Party::GIFT && party.gift() < BAG_COUNT && adventure.items(party.gift()) >= BAG_MAX) {
      advNotice = W_BAG_FULL;
      sfxPlay(SFX_DENY);
      return;
    }
    party.confirm();
    sfxPlay(SFX_TAP);
  } else if (balls::cancel.hit(x, y)) {
    leaveParty();
    sfxPlay(SFX_TAP);
  }
}

// Zwraca true, gdy wspolna gra przejmuje petle
bool partyLoop(uint32_t now) {
  if (!party.active()) return false;
  lastInteract = now;
  const auto before = party.state();
  const uint8_t turn = party.view().turn;
  const bool known = party.offerKnown();
  party.tick(now, esp_random());
  if (!party.active()) {
    leaveParty();
    return true;
  }
  if (before != party.state()) lockTouchBrief(350);
  if (before != party.state() || turn != party.view().turn || known != party.offerKnown()) cardDirty = true;
  if (party.state() == Party::Play && party.view().boss && !wildPmd.loaded && turn != party.view().turn) wildPmd.load(party.view().boss, false);
  if (turn && turn != party.view().turn) {
    const RaidView &r = party.view();
    const uint8_t me = party.me();
    battleAnim.begin({r.dealt[me] > 0, true}, {r.taken[me] > 0, true}, now);
  }
  if (turn && turn != party.view().turn) sfxPlay(party.view().taken[party.me()] ? SFX_ENEMY_HIT : SFX_PLAY);
  if (party.state() == Party::Done && !partyRewarded) {
    partyRewarded = true;
    if (party.kind() == Party::GIFT) {
      adventure.giftSent(pet.lastSeenEpoch / 86400UL);
      adventure.giftReceived(party.rewardId(), party.gift());
      sfxPlay(SFX_ITEM_USE);
    } else {
      const bool won = party.view().outcome == RAID_WON;
      if (won) adventure.raidWon(party.rewardId(), party.view().boss);
      sfxPlay(won ? SFX_BATTLE_WIN : SFX_BATTLE_LOSS);
    }
  }
  // animacja tylko w walce: ciagle rysowanie stolu zjadaloby krotkie dotkniecia
  if (cardDirty || !partyDrawn || (party.state() == Party::Play && now - partyDrawn >= (battleAnim.active(now) ? 50 : 190))) {
    renderParty();
    cardDirty = false;
    partyDrawn = now;
  }
  handleTouch();
  return true;
}

// ---------- liga: walka uzywa zwyklego ekranu walki ----------

void startLeagueBattle(uint8_t i) {
  const auto &c = league::challenge(i);
  startBattleWith(c.team[0], league::levelFor(pet.level(), c), 0);
  if (!battleOpen) {
    sfxPlay(SFX_DENY);
    return;
  }
  cardOpen = false;
  battleEnemy = league::rival(c, 0, battlePlayer);
  battleEnemy.hp = 0;
  battleRun = beginBattleRuntime(battlePlayer, battleEnemy);
  leagueFight = (int8_t)i;
  leagueRound = 0;
  leagueFirstWin = false;
  snprintf(battleMsg, sizeof battleMsg, W(W_ROUND_FMT), 1U, (unsigned)league::teamSize(c));
}

// Wygrana runda: kolejny stworek lidera albo koniec wyzwania
bool nextLeagueRound() {
  const auto &c = league::challenge((uint8_t)leagueFight);
  if (++leagueRound >= league::teamSize(c)) return false;
  battleDex = c.team[leagueRound];
  battleLevel = league::levelFor(pet.level(), c);
  battleEnemy = league::rival(c, leagueRound, battleRun.player);
  battleEnemy.hp = 0;
  battleRun = league::nextRound(battleRun, battleEnemy);
  battleTurn = {};
  battleAnim = {};
  snprintf(battleMsg, sizeof battleMsg, W(W_ROUND_FMT), leagueRound + 1U, (unsigned)league::teamSize(c));
  wildPmd.unload();
  wildPmd.load(battleDex, false);
  lockTouchBrief(350);
  sfxPlay(SFX_BATTLE_WIN);
  return true;
}
