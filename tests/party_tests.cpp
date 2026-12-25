// Rajd, prezent i wymiana z Pokeboxa przez radio, ktore gubi, powtarza i przestawia pakiety.
#include <deque>
#include <iostream>
#include <random>

#include "FakeFlash.h"
#include "party.h"
#include "trade.h"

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

static std::mt19937 rng(7);

struct Node;
struct Ether {
  std::vector<Node *> nodes;
  int loss = 0, twice = 0, mix = 0;  // procenty
};
struct Node : PvpLink {
  Ether &air;
  uint8_t mac[6] = {};
  std::deque<PvpInPacket> q;
  bool on = false;
  explicit Node(Ether &a, uint8_t id) : air(a) { mac[5] = id; a.nodes.push_back(this); }
  bool start(uint8_t *out) override { memcpy(out, mac, 6); return on = true; }
  void stop() override { on = false; q.clear(); }
  bool running() const override { return on; }
  bool send(const PvpOutPacket &p) override {
    for (Node *n : air.nodes) {
      if (n == this || !n->on || (!p.broadcast && memcmp(p.mac, n->mac, 6))) continue;
      PvpInPacket f;
      if (!pvpInPacketFrom(mac, p.data, p.len, f)) continue;
      if ((int)(rng() % 100) < air.loss) continue;
      n->q.push_back(f);
      if ((int)(rng() % 100) < air.twice) n->q.push_back(f);
      if ((int)(rng() % 100) < air.mix && n->q.size() > 1) std::swap(n->q[n->q.size() - 1], n->q[n->q.size() - 2]);
    }
    return true;
  }
  bool receive(PvpInPacket &f) override {
    if (q.empty()) return false;
    f = q.front();
    q.pop_front();
    return true;
  }
};

static RaidMember member(int16_t dex, uint8_t level) {
  const BattleStats s = wildBattleStats(dex, level);
  return { dex, level, 0, s.atk, s.def, s.spe };
}

static void testRaidEngine() {
  for (uint32_t seed = 0; seed < 500; seed++) EXPECT_EQ(DEX_TBL[Raid::bossFor(seed)].rarity, R_LEGENDARIO);
  for (int level : { 5, 20, 50, 100 }) {
    int won = 0, turns = 0;
    for (int i = 0; i < 400; i++) {
      Raid r;
      r.begin(member(1 + i % 9, level), member(25 + i % 60, level), rng());
      while (r.view().outcome == RAID_RUNNING) {
        BattleAction a[2];
        for (int k = 0; k < 2; k++)
          a[k] = r.view().hp[k] * 3 < r.view().max[k] && r.view().rests[k] ? BATTLE_REST : BATTLE_ATTACK_TYPE_A;
        const uint16_t before = r.view().bossHp;
        r.step(a[0], a[1], rng() % 100, rng() % 100);
        EXPECT_TRUE(r.view().bossHp <= before && r.view().hp[0] <= r.view().max[0] && r.view().hp[1] <= r.view().max[1]);
      }
      won += r.view().outcome == RAID_WON;
      turns += r.view().turn - 1;
    }
    printf("  rajd, poziom %3d: wygrane %d%%, srednio %.1f tur\n", level, won / 4, turns / 400.0);
    EXPECT_TRUE(won / 4 >= 60 && turns / 400.0 < 20);  // wspolna zabawa, nie sciana
  }
}

static void testRaidOverBadRadio() {
  for (int mode = 0; mode < 40; mode++) {
    Ether air;
    if (mode) air.loss = 35, air.twice = 25, air.mix = 25;
    Node x(air, 1), y(air, 2), z(air, 3);
    Party a(x), b(y), third(z);
    const uint32_t na = 1000 + rng() % 9999, nb = 20000 + rng() % 9999;
    EXPECT_TRUE(a.beginRaid(member(mode % 4 == 3 ? EAST_FIRST : 6, 40), "ANNA", mode % 2 ? na : nb, 0));
    EXPECT_TRUE(b.beginRaid(member(9, 42), "OLEK", mode % 2 ? nb : na, 0));
    uint32_t t = 0;
    bool joined = false;
    uint8_t lastA = 0, lastB = 0;
    for (; t < 600000 && !(a.state() == Party::Done && b.state() == Party::Done); t += 50) {
      a.tick(t, rng());
      b.tick(t, rng());
      if (a.paired() && b.paired() && !joined) joined = third.beginRaid(member(3, 10), "OBCY", 777777, t);
      if (joined) third.tick(t, rng());
      a.confirm();
      b.confirm();
      for (Party *p : { &a, &b }) if (p->state() == Party::Play && t % 300 == 0) p->act(BATTLE_ATTACK_TYPE_A, t);
      EXPECT_TRUE(a.view().turn >= lastA && b.view().turn >= lastB);
      lastA = a.view().turn;
      lastB = b.view().turn;
      if (a.state() > Party::Done || b.state() > Party::Done) break;
    }
    EXPECT_EQ(a.state(), Party::Done);
    EXPECT_EQ(b.state(), Party::Done);
    EXPECT_TRUE(!memcmp(&a.view(), &b.view(), sizeof(RaidView)));  // obie plytki widza ten sam koniec
    EXPECT_EQ(a.rewardId(), b.rewardId());
    EXPECT_EQ(a.code(), b.code());
    EXPECT_TRUE(!strcmp(a.partner(), "OLEK") && !strcmp(b.partner(), "ANNA"));
    EXPECT_TRUE(!third.paired());
  }
}

static void testGiftCancelLossAndVersion() {
  Ether air;
  Node x(air, 1), y(air, 2);
  Party a(x), b(y);
  uint32_t t = 0;
  const auto run = [&](uint32_t ms) { for (uint32_t end = t + ms; t < end; t += 50) { a.tick(t, rng()); b.tick(t, rng()); } };
  a.beginGift(BAG_TREAT, "ANNA", 10, t);
  b.beginGift(BAG_STONE, "OLEK", 20, t);
  run(1000);
  EXPECT_EQ(a.state(), Party::Offer);
  EXPECT_EQ(a.gift(), BAG_STONE);
  EXPECT_EQ(b.gift(), BAG_TREAT);
  a.confirm();
  run(1000);
  EXPECT_EQ(a.state(), Party::Ready);  // sam jeden glos nie wystarcza
  EXPECT_EQ(b.state(), Party::Offer);
  b.confirm();
  run(1000);
  EXPECT_EQ(a.state(), Party::Done);
  EXPECT_EQ(b.state(), Party::Done);
  a.close();
  b.close();

  a.beginGift(BAG_TREAT, "ANNA", 11, t);
  b.beginGift(BAG_STONE, "OLEK", 21, t);
  run(1000);
  b.close();
  run(1000);
  EXPECT_EQ(a.state(), Party::Cancel);
  a.close();

  // rajd i prezent nie lacza sie ze soba
  a.beginGift(BAG_TREAT, "ANNA", 12, t);
  b.beginRaid(member(9, 10), "OLEK", 22, t);
  run(2000);
  EXPECT_TRUE(!a.paired() && !b.paired());
  run(Party::SEARCH_MS);
  EXPECT_EQ(a.state(), Party::Cancel);
  a.close();
  b.close();

  // partner znika w trakcie rajdu: Lost, bez kary i bez nagrody
  a.beginRaid(member(6, 10), "ANNA", 13, t);
  b.beginRaid(member(9, 10), "OLEK", 23, t);
  run(1000);
  a.confirm();
  b.confirm();
  run(1000);
  EXPECT_EQ(a.state(), Party::Play);
  y.on = false;
  run(Party::LOST_MS + 1000);
  EXPECT_EQ(a.state(), Party::Lost);
  a.close();

  // inna wersja protokolu: jasny komunikat zamiast zgadywania
  a.beginGift(BAG_TREAT, "ANNA", 14, t);
  PvpInPacket odd;
  uint8_t mac[6] = { 9 }, raw[12] = {};
  memcpy(raw, &PVP_MAGIC, 2);
  raw[2] = 0xF3;
  raw[3] = Party::VERSION + 1;
  EXPECT_TRUE(pvpInPacketFrom(mac, raw, sizeof raw, odd));
  x.q.push_back(odd);
  run(100);
  EXPECT_EQ(a.state(), Party::Update);
  a.close();
}

// ---------- wymiana stworka z Pokeboxa ----------

struct Side {
  FakeFlash flash{PBX_FLASH_BYTES};
  Preferences marker;
  Pet pet;
  PetTeam team{pet};
  Pokebox box{flash, marker};
  Preferences &nvs() { return PetTestAccess::prefs(pet); }
  void boot() {
    pet.begin();
    team.begin();
    box.begin();
  }
  void fresh(uint32_t uid, bool fromBox) {
    boot();
    pet.chooseStarter(4);
    for (int i = 0; i < 3; i++) pet.eggTap();
    EXPECT_TRUE(!pet.isEgg());
    const PetSlot s = makeFreshSlot(1 + uid % 50, false, false, uid, 1, 2, 3);
    if (fromBox) box.add(s);
    else team.put(1, s);
    box.add(makeFreshSlot(60, false, false, uid + 5000, 1, 2, 3));
  }
  void copyFrom(Side &o) {
    flash.mem = o.flash.mem;
    marker = o.marker;
    nvs() = o.nvs();
    boot();
  }
  int copies(uint32_t uid) { return team.hasUid(uid) + (pet.uid == uid) + (box.find(uid) >= 0); }
  void power(int *budget) { nvs().budget = marker.budget = flash.budget = budget; }
};

static void testTradeCombinations() {
  int longest = 0;
  for (int kind = 0; kind < 4; kind++) {
    const bool boxA = kind & 1, boxB = kind & 2;
    for (int crash = -1; crash < 80; crash++) {  // -1: bez awarii
      Side a, b;
      a.fresh(101, boxA);
      b.fresh(202, boxB);
      Ether air;
      Node x(air, 1), y(air, 2);
      Trade left(a.team, x, &a.box), right(b.team, y, &b.box);
      uint32_t t = 0;
      EXPECT_TRUE(boxA ? left.beginBox(101, 11, t) : left.begin(1, 11, t));
      EXPECT_TRUE(boxB ? right.beginBox(202, 22, t) : right.begin(1, 22, t));
      for (int i = 0; i < 6; i++, t += 210) { left.tick(t); right.tick(t); }
      int budget = crash;
      if (crash >= 0) a.power(&budget);
      left.confirm();
      right.confirm();
      bool died = false;
      for (int i = 0; i < 12; i++, t += 210) {
        try {
          if (!died) left.tick(t);
        } catch (PowerLoss) { died = true; } catch (FlashPowerLoss) { died = true; }
        if (died) x.on = false;
        right.tick(t);
      }
      a.power(nullptr);
      if (!died) {
        longest = std::max(longest, crash);
        EXPECT_EQ(left.state(), Trade::Success);
        EXPECT_EQ(right.state(), Trade::Success);
        EXPECT_EQ(a.copies(202), 1);
        EXPECT_EQ(b.copies(101), 1);
        EXPECT_EQ(a.copies(101) + b.copies(202), 0);
        EXPECT_TRUE(!left.pending() && !right.pending());
        if (crash >= 0) break;  // budzet wystarczyl na calosc
        continue;
      }
      // restart po zaniku zasilania i dokonczenie sesji
      Side again;
      again.copyFrom(a);
      x.q.clear();
      Trade retry(again.team, x, &again.box);
      if (retry.pending()) {
        EXPECT_TRUE(retry.begin(0, 33, t));
        for (int i = 0; i < 40; i++, t += 210) { retry.tick(t); right.tick(t); }
      } else {
        // nic nie zapisano: gra odpowiada przy nastepnej wymianie
        Trade idle(again.team, x, &again.box);
        EXPECT_TRUE(idle.beginBox(boxA && again.copies(101) ? 101 : again.box.at(0).uid, 44, t));
        for (int i = 0; i < 40; i++, t += 210) { idle.tick(t); right.tick(t); }
      }
      EXPECT_TRUE(!again.nvs().isKey("trade") || right.pending());
      EXPECT_EQ(again.copies(101) + b.copies(101), 1);  // nigdy dwie sztuki i nigdy zero
      EXPECT_EQ(again.copies(202) + b.copies(202), 1);
      EXPECT_EQ(again.copies(101) + again.copies(202), 1);
    }
  }
  EXPECT_TRUE(longest > 3);
}

static void testBoxTradeGuards() {
  Side a;
  a.fresh(101, true);
  Ether air;
  Node x(air, 1);
  Trade t(a.team, x, &a.box), old(a.team, x);
  EXPECT_TRUE(!old.beginBox(101, 1, 0));
  EXPECT_TRUE(!t.beginBox(999, 1, 0));
  a.box.setFavorite(101, true);
  EXPECT_TRUE(!t.beginBox(101, 1, 0));
  a.box.setFavorite(101, false);
  EXPECT_TRUE(t.beginBox(101, 1, 0));
  t.close();
}

// Wymiana i rajd uzywaja tej samej anteny: jedna sesja nie moze udawac drugiej
static void testSharedRadio() {
  Side a;
  a.fresh(101, true);
  Ether air;
  Node x(air, 1);
  Trade trade(a.team, x, &a.box);
  Party party(x);
  EXPECT_TRUE(trade.beginBox(101, 1, 0));
  EXPECT_TRUE(trade.active() && !party.active());
  EXPECT_TRUE(!party.beginGift(BAG_TREAT, "ANNA", 5, 0));
  party.close();
  EXPECT_TRUE(trade.active());
  trade.tick(200000);  // zapomniany ekran wylacza radio
  EXPECT_TRUE(!trade.active());
  uint8_t journal[4] = {};
  a.nvs().putBytes("trade", journal, sizeof journal);
  EXPECT_TRUE(party.beginGift(BAG_TREAT, "ANNA", 5, 200000));
  EXPECT_TRUE(party.active() && !trade.active());
  trade.tick(400000);
  EXPECT_TRUE(trade.pending());  // cudza sesja nie kasuje dziennika
  EXPECT_TRUE(party.active());
  party.confirm();
  EXPECT_EQ(party.state(), Party::Search);
  party.close();
  EXPECT_TRUE(!x.running());
}

int main() {
  testSharedRadio();
  testRaidEngine();
  testRaidOverBadRadio();
  testGiftCancelLossAndVersion();
  testTradeCombinations();
  testBoxTradeGuards();
  if (failures) { std::cerr << failures << " FEHLER\n"; return 1; }
  puts("Party: raid, gift and Pokebox trade over a lossy radio OK");
}
