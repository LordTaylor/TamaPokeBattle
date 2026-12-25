// Przygoda: krainy, pogoda, inkubator, plecak, seria, liga, album, cele, teksty i ekrany.
#include <cmath>
#include <iostream>
#include <map>
#include <random>
#include <set>

#include "FakeFlash.h"
#include "adventure.h"
#include "adventure_ui.h"
#include "battle_moves.h"
#include "catch_ring.h"
#include "wardrobe.h"

uint32_t gMockMillis = 0;
SerialMock Serial;
static int failures = 0;

#define EXPECT_TRUE(expr) do { \
  if (!(expr)) { std::cerr << "FEHLER: " << __FILE__ << ":" << __LINE__ << ": " << #expr << "\n"; failures++; } \
} while (0)
#define EXPECT_EQ(actual, expected) do { \
  auto a_ = (actual); auto e_ = (expected); \
  if (!(a_ == e_)) { std::cerr << "FEHLER: " << __FILE__ << ":" << __LINE__ << ": " << #actual << " war " << +a_ << ", erwartet " << +e_ << "\n"; failures++; } \
} while (0)

struct PetTestAccess {
  static Preferences &prefs(Pet &p) { return p.prefs; }
};

static std::mt19937 rng(20261223);
static uint32_t roll(uint32_t n) { return rng() % n; }

// ---------- krainy i pogoda ----------

static void testEveryRegionIsReachable() {
  for (uint8_t region = 0; region <= AREA_COUNT; region++) {
    const encounter::Habitat home(region);
    EXPECT_TRUE(!home.has(-1) && !home.has(0));
    for (int16_t id = EAST_FIRST; id <= PET_COUNT; ++id) EXPECT_EQ(home.has(id), !region || region == AREA_COUNT);
    std::set<int16_t> wanted, seen;
    for (int16_t dex = 1; dex <= PET_COUNT; dex++)
      if (wildCatchEligible(dex) && (!region || home.has(dex))) wanted.insert(dex);
    EXPECT_TRUE(!wanted.empty());
    int rare = 0, legendary = 0, legendaryKinds = 0;
    for (int16_t dex : wanted) legendaryKinds += rarityOf(dex) == R_LEGENDARIO;
    constexpr int N = 60000;
    for (int i = 0; i < N; i++) {
      encounter::Context c;
      c.region = region;
      c.phase = i % 4;
      c.weather = (encounter::Weather)(i / 4 % encounter::WEATHER_COUNT);
      const int16_t dex = encounter::pick(c, roll(10000000), roll(100), roll(100));
      EXPECT_TRUE(wildCatchEligible(dex));
      if (region) EXPECT_TRUE(home.has(dex));
      rare += rarityOf(dex) == R_RARO;
      legendary += rarityOf(dex) == R_LEGENDARIO;
      seen.insert(dex);
    }
    // pogoda i pora dnia tylko przesuwaja szanse, niczego nie wykluczaja
    if (region) EXPECT_EQ(seen.size(), wanted.size());
    const char *name = region ? regions[region - 1].name : "wszystkie";
    printf("  %-10s gatunki %3zu/%3zu, rzadkie %4.1f%%\n", name, seen.size(), wanted.size(), rare * 100.0 / N);
    if (region == AREA_COUNT) EXPECT_EQ(rare, N);  // only rare characters live there
    else if (region) EXPECT_TRUE(rare * 100.0 / N > 20 && rare * 100.0 / N < 30);
    // okolo jednej na sto spotkan, w kazdej krainie, ktora ma swoje legendy
    if (legendaryKinds) EXPECT_TRUE(legendary * 100.0 / N > 0.7 && legendary * 100.0 / N < 1.3);
    else EXPECT_EQ(legendary, 0);
  }
}

static void testWeatherAndChainShiftOdds() {
  std::map<int, int> kinds;
  for (uint32_t e = 0; e < 4000; e++) kinds[encounter::weatherAt(e * 21600UL, e % (REGION_COUNT + 1))]++;
  for (int w = 0; w < encounter::WEATHER_COUNT; w++) EXPECT_TRUE(kinds[w] > 400);
  EXPECT_EQ(encounter::weatherAt(1000000, 3), encounter::weatherAt(1000000 / 21600 * 21600, 3));

  const auto share = [](encounter::Weather w, int16_t chain, auto match) {
    int hits = 0;
    for (int i = 0; i < 40000; i++) {
      encounter::Context c;
      c.region = 1;
      c.weather = w;
      c.chain = chain;
      hits += match(encounter::pick(c, roll(10000000), roll(100), roll(100)));
    }
    return hits / 400.0;
  };
  const auto wet = [](int16_t d) { return encounter::weatherLikes(encounter::RAIN, DEX_TBL[d].type1, DEX_TBL[d].type2); };
  const double calm = share(encounter::CLEAR, 0, wet), rain = share(encounter::RAIN, 0, wet);
  printf("  woda/prad/robaki w Kanto: spokojnie %.1f%%, deszcz %.1f%%\n", calm, rain);
  EXPECT_TRUE(rain > calm * 1.2 && rain < 85);
  const double same = share(encounter::CLEAR, 16, [](int16_t d) { return d == 16; });
  printf("  powrot gatunku z serii: %.1f%%\n", same);
  EXPECT_TRUE(same > 33 && same < 40);
  // spotkana legenda nie wraca jako seria
  const double again = share(encounter::CLEAR, 150, [](int16_t d) { return rarityOf(d) == R_LEGENDARIO; });
  EXPECT_TRUE(again < 1.5);
  // seria z innej krainy nie sciaga gatunku, ktory tu nie zyje
  encounter::Context c;
  c.region = 2;
  c.chain = 16;
  const encounter::Habitat johto(2);
  EXPECT_TRUE(!johto.has(16));
  for (int i = 0; i < 3000; i++) EXPECT_TRUE(johto.has(encounter::pick(c, roll(10000000), roll(100), 0)));
}

static void testEggsGetRarerWithSteps() {
  for (uint8_t region = 0; region <= AREA_COUNT; region++) {
    double score[3] = {};
    int legendary = 0;
    for (uint8_t tier = 0; tier < 3; tier++) {
      for (int i = 0; i < 6000; i++) {
        const int16_t dex = encounter::pickEgg(region, tier, roll(10000000), roll(100));
        EXPECT_TRUE(dex >= 1 && dex <= PET_COUNT);
        if (region) EXPECT_TRUE(encounter::Habitat(region).has(dex));
        if (!tier) EXPECT_TRUE(rarityOf(dex) != R_LEGENDARIO);
        legendary += rarityOf(dex) == R_LEGENDARIO;
        score[tier] += rarityOf(dex) != R_COMUN;
      }
    }
    if (region == AREA_COUNT) EXPECT_EQ(score[0], 6000);
    else EXPECT_TRUE(score[0] < score[1] && score[1] < score[2]);
    EXPECT_TRUE(legendary < 18000 * 2 / 100);  // srednio 1% na trzy dlugosci spaceru
  }
}

// ---------- liga ----------

static BattleAction clever(const BattleRuntime &b) {
  if (b.playerHp * 100 / b.playerMaxHp < 35 && b.restUsesLeft) return BATTLE_REST;
  const uint8_t a = battleTypeMove(b.player, 0), c = battleTypeMove(b.player, 1);
  const int pa = battleTypeEffectPct(a, b.enemy.type1, b.enemy.type2);
  const int pc = c ? battleTypeEffectPct(c, b.enemy.type1, b.enemy.type2) : 0;
  return pc > pa ? BATTLE_ATTACK_TYPE_B : BATTLE_ATTACK_TYPE_A;
}
static bool beats(int16_t species, uint8_t level, const league::Challenge &c) {
  const BattleStats me = wildBattleStats(species, level);
  BattleRuntime b = beginBattleRuntime(me, league::rival(c, 0, me));
  for (int i = 0;;) {
    for (;;) {
      const auto r = stepBattle(b, clever(b), roll(100));
      if (!r.battleEnded) continue;
      if (!r.playerWon) return false;
      break;
    }
    if (++i >= league::teamSize(c)) return true;
    b = league::nextRound(b, league::rival(c, i, me));
    EXPECT_TRUE(b.playerHp && b.playerHp <= b.playerMaxHp);
  }
}
static void testLeagueBalance() {
  const int16_t starters[][3] = { { 1, 4, 7 }, { 2, 5, 8 }, { 3, 6, 9 }, { 3, 6, 9 } };
  const uint8_t levels[] = { 5, 20, 50, 100 };
  for (int l = 0; l < 4; l++) {
    printf("  liga, poziom %3u:", levels[l]);
    for (int i = 0; i < league::CHALLENGES; i++) {
      int best = 0, worst = 100;
      for (int16_t s : starters[l]) {
        int won = 0;
        for (int k = 0; k < 400; k++) won += beats(s, levels[l], league::challenge(i));
        won /= 4;
        best = std::max(best, won);
        worst = std::min(worst, won);
      }
      printf(" %d-%d", worst, best);
      EXPECT_TRUE(best >= 25);  // kazdy lider jest do przejscia bez treningu
      EXPECT_TRUE(worst >= 5);  // i zaden starter nie jest slepa uliczka
    }
    puts("");
  }
  EXPECT_TRUE(!league::unlocked(0x7F, league::FINAL));
  EXPECT_TRUE(league::unlocked(0xFF, league::FINAL));
  EXPECT_EQ(league::levelFor(1, league::challenge(0)), 1);
  EXPECT_EQ(league::levelFor(100, league::challenge(8)), 100);
}

// ---------- stan przygody ----------

struct World {
  FakeFlash flash{PBX_FLASH_BYTES};
  Preferences marker;
  Pet pet;
  PetTeam team{pet};
  Pokebox box{flash, marker};
  Adventure adv{PetTestAccess::prefs(pet), pet};
  Preferences &nvs() { return PetTestAccess::prefs(pet); }
  void boot() {
    pet.begin();
    team.begin();
    box.begin();
    adv.begin();
  }
  void fresh() {
    boot();
    pet.chooseStarter(4);
    for (int i = 0; i < 3; i++) pet.eggTap();
    EXPECT_TRUE(!pet.isEgg());
  }
  void copyFrom(World &o) {
    flash.mem = o.flash.mem;
    marker = o.marker;
    nvs() = o.nvs();
    nvs().crashAfter = -1;
    boot();
  }
};
static const uint8_t GENES[3] = { 5, 6, 7 };

static void testDefaultsAndDamage() {
  World w;
  w.fresh();
  EXPECT_EQ(w.adv.region(), 0);
  EXPECT_TRUE(!w.adv.eggPresent());
  EXPECT_EQ(w.adv.albumCount(), 0);
  EXPECT_EQ(w.adv.shinyBonus(), 0);
  uint8_t junk[400];
  memset(junk, 0xA5, sizeof junk);
  w.nvs().putBytes("incub", junk, 16);
  w.nvs().putBytes("bag2", junk, BAG_COUNT);
  w.nvs().putBytes("chain", junk, 4);
  w.nvs().putBytes("album", junk, 400);
  w.nvs().putBytes("world", junk, 3);
  w.nvs().putUChar("trvl", 200);
  w.adv.begin();
  EXPECT_EQ(w.adv.region(), 0);
  EXPECT_TRUE(!w.adv.eggPresent());
  EXPECT_EQ(w.adv.items(BAG_STONE), BAG_MAX);
  EXPECT_EQ(w.adv.albumCount(), 0);
  EXPECT_EQ(w.adv.chain().count, 0);
  EXPECT_EQ(w.adv.stats().badges, 0);
}

static void testIncubator() {
  World w;
  w.fresh();
  EXPECT_TRUE(w.adv.travelTo(3));
  EXPECT_TRUE(!w.adv.travelTo(AREA_COUNT + 1));
  EXPECT_TRUE(w.adv.startEgg(0, 777, 5, 50, true, GENES));
  EXPECT_TRUE(!w.adv.startEgg(0, 778, 5, 50, true, GENES));
  const int16_t species = w.adv.incubated().species;
  PetSlot got;
  EXPECT_EQ(w.adv.hatch(w.team, w.box, got), Adventure::HATCH_NOT_READY);
  EXPECT_TRUE(!w.adv.walk(499));
  w.adv.flush();
  w.adv.begin();
  EXPECT_EQ(w.adv.stepsLeft(), 1);
  EXPECT_EQ(w.adv.incubated().species, species);
  EXPECT_TRUE(w.adv.walk(60000));
  EXPECT_TRUE(!w.adv.walk(10));
  for (int i = 0; w.team.count() < TEAM_SIZE - (w.team.count() == TEAM_SIZE ? 0 : 0) && i < TEAM_SIZE; i++)
    if (!w.team.occupied(i)) w.team.put(i, makeFreshSlot(7, false, false, 900 + i, 1, 1, 1));
  EXPECT_EQ(w.adv.hatch(w.team, w.box, got), Adventure::HATCH_BOX);
  EXPECT_EQ(got.speciesId, species);
  EXPECT_TRUE(got.flags & SLOT_FLAG_SHINY);
  EXPECT_TRUE(w.box.find(777) >= 0);
  EXPECT_TRUE(!w.adv.eggPresent());
  EXPECT_EQ(w.adv.stats().hatched, 1);
  EXPECT_EQ(w.adv.albumAt(0).kind, ALBUM_HATCH);
  for (uint32_t i = 0; !w.box.full(); i++) w.box.add(makeFreshSlot(7, false, false, 5000 + i, 1, 1, 1));
  EXPECT_TRUE(w.adv.startEgg(0, 779, 5, 50, false, GENES));
  w.adv.walk(500);
  EXPECT_EQ(w.adv.hatch(w.team, w.box, got), Adventure::HATCH_NO_ROOM);
  EXPECT_TRUE(w.adv.eggReady());  // jajko czeka na miejsce
}

// Zasilanie znika przy kazdym zapisie odbioru: po restarcie dokladnie jeden stworek
static void testHatchSurvivesPowerLoss() {
  int done = 0;
  for (int crash = 0; crash < 600 && !done; crash++) {
    World w;
    w.fresh();
    w.adv.startEgg(0, 777, 5, 50, false, GENES);
    w.adv.walk(500);
    PetSlot got;
    int budget = crash;
    w.nvs().budget = w.marker.budget = w.flash.budget = &budget;
    try {
      w.adv.hatch(w.team, w.box, got);
      done = crash + 1;
    } catch (PowerLoss) {
    } catch (FlashPowerLoss) {
    }
    w.nvs().budget = w.marker.budget = w.flash.budget = nullptr;
    World after;
    after.copyFrom(w);
    if (after.adv.eggPresent()) {
      const auto where = after.adv.hatch(after.team, after.box, got);
      EXPECT_TRUE(where == Adventure::HATCH_TEAM || where == Adventure::HATCH_BOX);
    }
    const int copies = after.team.hasUid(777) + (after.pet.uid == 777) + (after.box.find(777) >= 0);
    EXPECT_EQ(copies, 1);
    EXPECT_TRUE(!after.adv.eggPresent());
  }
  printf("  odbior jajka: %d punktow zaniku zasilania\n", done - 1);
  EXPECT_TRUE(done > 3);
}

static void testBagChainLeagueAndRewards() {
  World w;
  w.fresh();
  for (int i = 0; i < 12; i++) w.adv.give(BAG_GOOD_BALL);
  EXPECT_EQ(w.adv.items(BAG_GOOD_BALL), BAG_MAX);
  EXPECT_TRUE(w.adv.take(BAG_GOOD_BALL));
  w.nvs().failWrites = true;
  EXPECT_TRUE(!w.adv.take(BAG_GOOD_BALL));
  EXPECT_TRUE(!w.adv.give(BAG_TREAT));
  w.nvs().failWrites = false;
  EXPECT_EQ(w.adv.items(BAG_GOOD_BALL), BAG_MAX - 1);
  EXPECT_TRUE(!w.adv.use(BAG_GOOD_BALL));
  EXPECT_TRUE(!w.adv.use(BAG_TREAT));

  w.adv.met(16);
  EXPECT_EQ(w.adv.shinyBonus(), 0);
  w.adv.met(16);
  EXPECT_EQ(w.adv.shinyBonus(), 2);
  for (int i = 0; i < 200; i++) w.adv.met(16);
  EXPECT_EQ(w.adv.shinyBonus(), 40);
  EXPECT_TRUE(w.adv.shinyChance() <= 80);
  w.adv.begin();
  EXPECT_EQ(w.adv.chain().count, 99);
  w.adv.met(19);
  EXPECT_EQ(w.adv.chain().count, 1);
  EXPECT_EQ(w.adv.chain().best, 99);

  bool first = false;
  w.adv.leagueResult(0, false, first);
  EXPECT_TRUE(!first && !w.adv.stats().badges);
  w.adv.leagueResult(0, true, first);
  EXPECT_TRUE(first);
  w.adv.leagueResult(0, true, first);
  EXPECT_TRUE(!first);
  EXPECT_EQ(w.adv.items(BAG_GREAT_BALL), 1);
  EXPECT_EQ(w.adv.stats().leagueWins, 2);

  EXPECT_TRUE(w.adv.raidWon(42, 150));
  EXPECT_TRUE(!w.adv.raidWon(42, 150));
  EXPECT_TRUE(w.adv.giftReceived(43, BAG_TREAT));
  EXPECT_TRUE(!w.adv.giftReceived(43, BAG_TREAT));
  w.adv.begin();
  EXPECT_TRUE(!w.adv.giftReceived(43, BAG_TREAT));
  w.adv.giftSent(20000);
  EXPECT_TRUE(!w.adv.giftAvailable(20000));
  EXPECT_TRUE(w.adv.giftAvailable(20001));
  for (int i = 0; i < 80; i++) w.adv.note(ALBUM_NEW, 1 + i);
  EXPECT_EQ(w.adv.albumCount(), ALBUM_SIZE);
  EXPECT_EQ(w.adv.albumAt(0).species, 80);
}

static void testRewardsWaitForBagSpace() {
  World w;
  w.fresh();
  w.adv.give(BAG_GREAT_BALL, BAG_MAX);
  w.adv.give(BAG_STONE, BAG_MAX);
  bool first = false;
  w.adv.leagueResult(1, true, first);  // odd challenge: ball and stone
  EXPECT_TRUE(first);
  EXPECT_TRUE(w.adv.raidWon(42, 150));
  EXPECT_TRUE(!w.adv.raidWon(42, 150));
  EXPECT_EQ(w.adv.waiting(BAG_GREAT_BALL), 2);
  EXPECT_EQ(w.adv.waiting(BAG_STONE), 2);
  w.adv.begin();  // restart
  EXPECT_EQ(w.adv.items(BAG_GREAT_BALL), BAG_MAX);
  EXPECT_EQ(w.adv.waiting(BAG_GREAT_BALL), 2);
  EXPECT_TRUE(w.adv.take(BAG_GREAT_BALL));  // the free place takes a waiting reward
  EXPECT_EQ(w.adv.items(BAG_GREAT_BALL), BAG_MAX);
  EXPECT_EQ(w.adv.waiting(BAG_GREAT_BALL), 1);
  EXPECT_TRUE(w.adv.take(BAG_GREAT_BALL));
  EXPECT_TRUE(w.adv.take(BAG_GREAT_BALL));
  w.adv.begin();
  EXPECT_EQ(w.adv.items(BAG_GREAT_BALL), BAG_MAX - 1);
  EXPECT_EQ(w.adv.waiting(BAG_GREAT_BALL), 0);
  EXPECT_EQ(w.adv.waiting(BAG_STONE), 2);
}

static void testGoals() {
  World w;
  w.fresh();
  while (w.adv.checkGoals() != GOAL_COUNT) {}
  EXPECT_TRUE(!w.adv.companionUnlocked(COMP_FLAG));
  w.pet.stepsTotal = 60000;
  EXPECT_EQ(w.adv.checkGoals(), GOAL_STEPS10K);
  EXPECT_EQ(w.adv.checkGoals(), GOAL_STEPS50K);
  EXPECT_EQ(w.adv.checkGoals(), GOAL_COUNT);
  EXPECT_TRUE(w.adv.companionUnlocked(COMP_FLAG));
  EXPECT_EQ(w.adv.items(BAG_STONE), 1);
  EXPECT_TRUE(w.adv.nextGoal() != GOAL_COUNT);
  w.adv.begin();
  EXPECT_EQ(w.adv.checkGoals(), GOAL_COUNT);
  for (uint8_t id = 1; id < COMP_COUNT; id++) {
    int sources = 0;
    for (int g = 0; g < GOAL_COUNT; g++) sources += Adventure::goalCompanion((Goal)g) == id;
    EXPECT_EQ(sources, 1);  // kazdy dodatek ma dokladnie jeden cel
  }
  // dodatek siedzi obok czapki i medali, niczego nie nadpisuje
  w.pet.setHat(1);
  const uint16_t medals = w.pet.medals & 0x0FFF;
  w.pet.setCompanion(COMP_GLASSES);
  EXPECT_EQ(w.pet.companion(), COMP_GLASSES);
  EXPECT_EQ(w.pet.medals & 0x0FFF, medals);
  EXPECT_EQ(w.pet.look(), 1 | COMP_GLASSES << 3);
}

// ---------- teksty i ekrany ----------

static std::string marks(const char *s) {
  std::string out;
  for (; *s; s++)
    if (*s == '%') {
      out += '%';
      while (*++s && !isalpha(*s)) out += *s;
      out += *s;
    }
  return out;
}
static void testTexts() {
  for (int id = 0; id < W_COUNT; id++)
    for (int l = 0; l < LANG_COUNT; l++) {
      const char *s = worldText((WorldText)id, l);
      EXPECT_TRUE(s && *s);
      EXPECT_TRUE(marks(s) == marks(worldText((WorldText)id, LANG_EN)));
      int width = 0;
      for (auto p = s; *p;) width += pocket::nextGlyph(p).width;
      if (326 * 24 / width < 14) {  // najszerszy napis: 326 px
        std::cerr << "FEHLER: za dlugi tekst: " << s << "\n";
        failures++;
      }
    }
}

static uint16_t frame[466 * 466 + 2];
static void round_(pocket::Rect r) {
  for (int x : { r.x + 12, r.x + r.w - 13 })
    for (int y : { r.y + 6, r.y + r.h - 7 }) EXPECT_TRUE((x - 233) * (x - 233) + (y - 233) * (y - 233) < 233 * 233);
}
static void testScreens() {
  frame[0] = frame[466 * 466 + 1] = 12345;
  pocket::View v{frame + 1};
  for (auto r : advui::hub) round_(r);
  for (auto r : advui::halves) round_(r);
  round_(advui::mainButton);
  for (int i = 0; i < 3; i++) round_(advui::egg(i));
  for (int i = 0; i < league::CHALLENGES; i++) round_(advui::badge(i));
  for (int i = 0; i < league::CHALLENGES; i++)
    for (int k = 0; k < i; k++) {
      const auto a = advui::badge(i), b = advui::badge(k);
      EXPECT_TRUE(a.x >= b.x + b.w || b.x >= a.x + a.w || a.y >= b.y + b.h || b.y >= a.y + a.h);
    }
  World w;
  w.fresh();
  const uint8_t *none[4] = {};
  for (int l = 0; l < LANG_COUNT; l++) {
    gLang = (Lang)l;
    advui::drawHub(v, l % 2);
    advui::TravelView t = {};
    t.region = 1 + l;
    t.total = 151;
    t.found = l;
    t.weather = (encounter::Weather)(l % 4);
    t.chain = 9;
    t.chainName = "BULBASAUR";
    t.steps = 900 * (l % 2);
    advui::drawTravel(v, t);
    advui::drawEggPick(v);
    for (int left : { 3000, 1500, 0 }) advui::drawEgg(v, left, 3000);
    advui::drawHatched(v, nullptr, "BULBASAUR", true, W_IN_BOX);
    advui::drawLeague(v, 0x55 << l);
    for (int i = 0; i < league::CHALLENGES; i++) advui::drawLeader(v, i, 3, 50, none, "WATER", "GRASS");
    advui::AlbumLine lines[4] = {};
    for (auto &line : lines) line.kind = W(W_A_NEW), line.what = "PIKACHU", strcpy(line.date, "23.12");
    advui::drawAlbum(v, lines, 4, 0, 13);
    advui::drawAlbum(v, lines, 0, 0, 1);
    for (int p = 0; p < 3; p++) advui::drawGoals(v, w.adv, p);
    advui::drawTogether(v, nullptr);
    advui::drawBag(v, w.adv, W_AUTO_BALL);
  }
  for (uint8_t id = 1; id < COMP_COUNT; id++) {
    // takze przy samej krawedzi obrazu
    for (int x : { 0, 200, 450 }) for (int y : { 0, 200, 450 }) v.companion(id, x, y, 60, { x - 60, y, 120, 100 }, 0);
    wardrobe::Picker p;
    p.begin(0, 0, 1 << id);
    EXPECT_EQ(p.tap(wardrobe::tabs.cx(), wardrobe::tabs.cy()), wardrobe::Picker::Preview);
    const auto r = wardrobe::tile(id - 1);
    p.tap(r.cx(), r.cy());
    EXPECT_EQ(p.extra, id);
    p.step(1);
    p.step(1);
    EXPECT_EQ(p.extra, id);  // pomija zablokowane
    const auto q = wardrobe::tile(id % 6);
    p.tap(q.cx(), q.cy());
    EXPECT_EQ(p.extra, id);
    EXPECT_EQ(p.refused, id % 6 + 1);
    wardrobe::draw(v, p, "TEST");
  }
  round_(wardrobe::tabs);
  EXPECT_TRUE(frame[0] == 12345 && frame[466 * 466 + 1] == 12345);
}

int main() {
  testEveryRegionIsReachable();
  testWeatherAndChainShiftOdds();
  testEggsGetRarerWithSteps();
  testLeagueBalance();
  testDefaultsAndDamage();
  testIncubator();
  testHatchSurvivesPowerLoss();
  testBagChainLeagueAndRewards();
  testRewardsWaitForBagSpace();
  testGoals();
  testTexts();
  testScreens();
  if (failures) { std::cerr << failures << " FEHLER\n"; return 1; }
  puts("World: regions, eggs, league, bag, goals, texts and screens OK");
}
