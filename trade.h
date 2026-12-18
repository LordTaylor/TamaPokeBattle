#pragma once
#include "pet_team.h"
#include "pvp_link.h"

// Only reserve slots can be traded. A durable vote locks the team until
// the peer either cancels before voting, or both finish the same exchange.
class Trade {
 public:
  enum State : uint8_t { Idle, Search, Offer, Ready, Vote, Commit, Done, Success, Cancel, Error };
  Trade(PetTeam &team, PvpLink &radio): team(team), radio(radio) {}
  bool begin(uint8_t index, uint32_t nonce, uint32_t now, int16_t sample=0);
  void tick(uint32_t now);
  void confirm();
  void close();
  bool pending() const { return team.store().isKey("trade"); }
  bool active() const { return radio.running(); }
  bool testing() const { return trial; }
  State state() const { return phase; }
  const PetSlot &give() const { return j.mine; }
  const PetSlot &take() const { return j.other; }
  const char *partner() const { return j.name; }
  unsigned code() const { return (j.local ^ j.remote)%10000; }
 private:
  PetTeam &team;
  PvpLink &radio;
  State phase=Idle;
  bool trial=false;
  uint32_t started=0, sent=0, finished=0;
#pragma pack(push,1)
  struct Journal {
    uint32_t local,remote;
    uint8_t mac[6],index;
    State vote;
    PetSlot mine,other;
    char name[TRAINER_NAME_MAX+1];
    uint32_t crc;
  } j{};
#pragma pack(pop)
  void transmit(State s);
  void receive(const PvpInPacket &p,uint32_t now);
  bool persist(State s);
  void apply();
  void finish(State s,uint32_t now);
};
