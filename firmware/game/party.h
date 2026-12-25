#pragma once
#include "adventure.h"
#include "pvp_link.h"
#include "raid.h"

// Wspolna gra dwoch plytek poza PvP i wymiana: rajd oraz prezent. Kazda ramka niesie caly stan nadawcy,
// wiec zgubione, powtorzone i przestawione pakiety nie wymagaja osobnych potwierdzen.
// Transmisja jest jawna: kod sluzy do porownania ekranow, nie jest zabezpieczeniem.
class Party {
 public:
  enum Kind : uint8_t { RAID = 1, GIFT = 2 };
  enum State : uint8_t {
    Idle, Search, Offer, Ready,  // szukam, widze partnera, zgodzilem sie
    Play,                        // rajd trwa
    Done,                        // rajd rozstrzygniety albo prezent odebrany
    Cancel, Lost, Update,        // odwolane, partner zniknal, partner ma inna wersje gry
  };
  static constexpr uint8_t VERSION = 2;  // 2: East Blue may join a raid
  static constexpr uint32_t SEARCH_MS = 60000, SILENT_MS = 4000, LOST_MS = 25000, TURN_MS = 20000, LINGER_MS = 12000;

  explicit Party(PvpLink &radio) : radio(radio) {}
  bool beginRaid(const RaidMember &me, const char *trainer, uint32_t nonce, uint32_t now);
  bool beginGift(BagItem item, const char *trainer, uint32_t nonce, uint32_t now);
  void tick(uint32_t now, uint32_t roll);  // roll: swiezy los, uzywa go tylko gospodarz
  void confirm();
  void act(BattleAction a, uint32_t now);
  void close();

  bool active() const { return opened && radio.running(); }  // radio dzielone z wymiana
  State state() const { return phase; }
  Kind kind() const { return what; }
  bool offerKnown() const { return what == GIFT ? theirGift < BAG_COUNT : theirMember.species > 0; }
  bool paired() const { return remote != 0; }
  bool host() const { return local > remote; }
  uint8_t me() const { return host() ? 0 : 1; }
  bool acted() const { return myTurn == shown.turn && myAction != RAID_NO_ACTION; }
  bool partnerSilent(uint32_t now) const { return paired() && now - heard > SILENT_MS; }
  unsigned code() const { return (local ^ remote) % 10000; }
  uint32_t rewardId() const { const uint32_t id = local ^ remote; return id ? id : 1; }
  const char *partner() const { return theirName; }
  const RaidMember &mine() const { return member; }
  const RaidMember &theirs() const { return theirMember; }
  const RaidView &view() const { return shown; }
  BagItem gift() const { return theirGift; }
  BagItem ownGift() const { return myGift; }

 private:
#pragma pack(push, 1)
  union Body {
    RaidMember member;
    RaidView view;
    struct { uint8_t turn, action; } move;
    uint8_t item;
    uint8_t raw[36];
  };
  struct Frame {
    uint16_t magic;
    uint8_t protocol, version;
    uint8_t kind;
    uint8_t state;
    uint32_t from, to;
    uint16_t seq;
    Body body;
    char trainer[TRAINER_NAME_MAX + 1];
    uint32_t crc;
  };
#pragma pack(pop)
  static_assert(sizeof(Frame) <= PVP_MAX_PACKET && sizeof(RaidView) <= sizeof(Body::raw), "party frame");

  PvpLink &radio;
  State phase = Idle;
  bool opened = false;
  Kind what = RAID;
  uint32_t local = 0, remote = 0;
  uint8_t mac[6] = {};
  char name[TRAINER_NAME_MAX + 1] = "", theirName[TRAINER_NAME_MAX + 1] = "";
  RaidMember member = {}, theirMember = {};
  BagItem myGift = BAG_COUNT, theirGift = BAG_COUNT;
  Raid raid;
  RaidView shown = {};
  uint8_t myAction = RAID_NO_ACTION, theirAction = RAID_NO_ACTION, myTurn = 0;
  uint32_t started = 0, sent = 0, heard = 0, turnAt = 0, ended = 0;
  uint16_t seq = 0, seen = 0;

  bool open(Kind kind, const char *trainer, uint32_t nonce, uint32_t now);
  void transmit(uint32_t now);
  void receive(const PvpInPacket &p, uint32_t now);
  bool acceptBody(const Frame &f);
  void readPlay(const Frame &f, uint32_t now);
  void startPlay(uint32_t now);
  void finish(State s, uint32_t now);
};
