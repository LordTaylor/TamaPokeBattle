#include "party.h"
#include <stddef.h>
#include <string.h>

namespace {
constexpr uint8_t PROTOCOL = 0xF3;  // obok PvP i wymiany (0xF1, 0xF2)
constexpr uint32_t SEND_MS = 150;
}

bool Party::open(Kind kind, const char *trainer, uint32_t nonce, uint32_t now) {
  if (radio.running() || !nonce) return false;
  what = kind;
  phase = Search;
  local = nonce;
  remote = 0;
  memset(mac, 0, sizeof(mac));
  memset(name, 0, sizeof(name));
  memset(theirName, 0, sizeof(theirName));
  strncpy(name, trainer, sizeof(name) - 1);
  theirMember = {};
  theirGift = BAG_COUNT;
  shown = {};
  myAction = theirAction = RAID_NO_ACTION;
  myTurn = 0;
  seq = seen = 0;
  started = heard = now;
  sent = now - SEND_MS;
  uint8_t own[6];
  opened = radio.start(own);
  if (opened) return true;
  phase = Idle;
  return false;
}

bool Party::beginRaid(const RaidMember &m, const char *trainer, uint32_t nonce, uint32_t now) {
  if (!Raid::valid(m)) return false;
  member = m;
  return open(RAID, trainer, nonce, now);
}

bool Party::beginGift(BagItem item, const char *trainer, uint32_t nonce, uint32_t now) {
  if (item >= BAG_COUNT) return false;
  myGift = item;
  return open(GIFT, trainer, nonce, now);
}

void Party::finish(State s, uint32_t now) {
  phase = s;
  ended = now;
  sent = now - SEND_MS;  // wiadomosc o koncu idzie od razu
}

void Party::startPlay(uint32_t now) {
  if (what == GIFT) {
    finish(Done, now);
    return;
  }
  phase = Play;
  turnAt = now;
  if (!host()) return;
  raid.begin(member, theirMember, rewardId());
  shown = raid.view();
}

void Party::confirm() {
  if (phase == Offer && offerKnown()) phase = Ready;
}

void Party::act(BattleAction a, uint32_t now) {
  if (phase != Play || shown.turn == 0 || acted() || !shown.hp[me()]) return;
  myAction = a;
  myTurn = shown.turn;
  sent = now - SEND_MS;
}

void Party::close() {
  if (!active()) return;
  if (paired() && phase >= Offer && phase <= Play) {
    phase = Cancel;
    transmit(0);
  }
  radio.stop();
  opened = false;
  phase = Idle;
}

void Party::transmit(uint32_t now) {
  Frame f;
  memset(&f, 0, sizeof(f));
  f.magic = PVP_MAGIC;
  f.protocol = PROTOCOL;
  f.version = VERSION;
  f.kind = what;
  f.state = phase;
  f.from = local;
  f.to = remote;
  f.seq = ++seq;
  if (paired()) {  // przed sparowaniem nie zdradzamy niczego
    memcpy(f.trainer, name, sizeof(f.trainer));
    if (what == GIFT) f.body.item = myGift;
    else if (phase == Offer || phase == Ready) f.body.member = member;
    else if (host()) f.body.view = shown;
    else f.body.move = { myTurn, myAction };
  }
  f.crc = petSlotCrc(&f, offsetof(Frame, crc));
  PvpOutPacket p;
  p.broadcast = !paired();
  memcpy(p.mac, mac, sizeof(mac));
  p.len = sizeof(f);
  memcpy(p.data, &f, sizeof(f));
  radio.send(p);
  sent = now;
}

// Oferta partnera nie moze sie zmienic po pokazaniu na ekranie
bool Party::acceptBody(const Frame &f) {
  if (what == GIFT) {
    if (f.body.item >= BAG_COUNT) return false;
    if (theirGift == BAG_COUNT) theirGift = (BagItem)f.body.item;
    return theirGift == f.body.item;
  }
  if (!Raid::valid(f.body.member)) return false;
  if (!theirMember.species) theirMember = f.body.member;
  return !memcmp(&theirMember, &f.body.member, sizeof(theirMember));
}

void Party::readPlay(const Frame &f, uint32_t now) {
  if (host()) {
    if (f.body.move.turn == shown.turn && f.body.move.action < PVP_ACTION_COUNT) theirAction = f.body.move.action;
    return;
  }
  const RaidView &v = f.body.view;
  if (v.turn < shown.turn || v.boss < 1 || v.boss > DEX_COUNT || v.outcome > RAID_LOST || !v.bossMax || !v.max[0] || !v.max[1]) return;
  if (v.turn != shown.turn) turnAt = now;
  shown = v;
  if (shown.outcome != RAID_RUNNING && phase == Play) finish(Done, now);
}

void Party::receive(const PvpInPacket &p, uint32_t now) {
  if (p.len < offsetof(Frame, kind)) return;
  Frame f;
  memset(&f, 0, sizeof(f));
  memcpy(&f, p.data, p.len < sizeof(f) ? p.len : sizeof(f));
  if (f.magic != PVP_MAGIC || f.protocol != PROTOCOL) return;
  if (f.version != VERSION) {  // dalszych pol innej wersji nie czytamy
    if (phase == Search) finish(Update, now);
    return;
  }
  if (p.len != sizeof(f) || f.crc != petSlotCrc(&f, offsetof(Frame, crc))) return;
  if (f.kind != what || !f.from || f.from == local || f.state > Cancel) return;
  if (phase == Search && ((f.state == Search && !f.to) || ((f.state == Offer || f.state == Ready) && f.to == local))) {
    memcpy(mac, p.mac, sizeof(mac));
    remote = f.from;
    seen = 0;
    phase = Offer;
    started = heard = now;
  }
  if (f.to != local || f.from != remote || memcmp(mac, p.mac, sizeof(mac))) return;  // trzecia plytka
  if (seen && (int16_t)(f.seq - seen) <= 0) return;  // powtorzony albo spozniony
  seen = f.seq;
  heard = now;
  memcpy(theirName, f.trainer, sizeof(theirName));
  theirName[sizeof(theirName) - 1] = 0;

  if (f.state == Cancel) {
    if (phase >= Offer && phase <= Play) finish(Cancel, now);
    return;
  }
  if (what == GIFT || f.state == Offer || f.state == Ready) {
    if (!acceptBody(f)) return;
  } else if (phase == Play || phase == Done) {
    readPlay(f, now);
  }
  if (phase == Ready && f.state >= Ready && f.state <= Done) {
    startPlay(now);
    if (what == RAID && f.state != Ready) readPlay(f, now);
  }
}

void Party::tick(uint32_t now, uint32_t roll) {
  if (!active()) return;
  PvpInPacket p;
  for (int n = 0; n < 12 && radio.receive(p); n++) receive(p, now);

  if (phase == Play && host()) {
    const bool mineDue = shown.hp[0] > 0, theirsDue = shown.hp[1] > 0;
    const bool complete = (!mineDue || acted()) && (!theirsDue || theirAction != RAID_NO_ACTION);
    // po limicie czasu brakujacy ruch zastepuje zwykly atak, ale nie wtedy, gdy partner wlasnie zniknal
    const bool late = now - turnAt > TURN_MS && !partnerSilent(now);
    if (complete || late) {
      const BattleAction a = acted() ? (BattleAction)myAction : BATTLE_ATTACK;
      const BattleAction b = theirAction != RAID_NO_ACTION ? (BattleAction)theirAction : BATTLE_ATTACK;
      raid.step(a, b, roll % 100, (roll >> 8) % 100);
      shown = raid.view();
      myAction = theirAction = RAID_NO_ACTION;
      turnAt = now;
      sent = now - SEND_MS;
      if (shown.outcome != RAID_RUNNING) finish(Done, now);
    }
  }

  if (phase == Search && now - started > SEARCH_MS) finish(Cancel, now);
  if (paired() && phase >= Offer && phase <= Play && now - heard > LOST_MS) finish(Lost, now);  // bez kary
  if ((phase == Offer || phase == Ready) && now - started > 2 * SEARCH_MS) finish(Cancel, now);
  if (phase >= Done && now - ended > LINGER_MS) {
    if (now - ended > SEARCH_MS) close();  // zapomniany ekran nie trzyma radia
    return;
  }
  if (phase != Lost && phase != Update && now - sent >= SEND_MS) transmit(now);
}
