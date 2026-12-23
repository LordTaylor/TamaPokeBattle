#include "trade.h"
#include <stddef.h>

namespace {
#pragma pack(push,1)
struct Frame {
  uint16_t magic;
  uint8_t protocol;
  Trade::State state;
  uint32_t from,to;
  PetSlot member;
  char trainer[TRAINER_NAME_MAX+1];
  uint32_t crc;
};
#pragma pack(pop)
static_assert(sizeof(Frame)<=PVP_MAX_PACKET,"trade frame");
bool valid(const PetSlot &s) {
  return s.version==PET_SLOT_VERSION && s.uid && s.speciesId>0 && s.speciesId<=DEX_COUNT &&
    !(s.flags & 0xc0) && (s.flags>>3)<HAT_COUNT && !s.nick[sizeof s.nick-1] &&
    s.fullness<=100 && s.joy<=100 && s.energy<=100 && s.hygiene<=100 && s.bond<=100 &&
    s.trAtk<=100 && s.trDef<=100 && s.trSpe<=100 && s.ageMinutes<0x80000000u &&
    s.geneAtk>=90 && s.geneAtk<=110 && s.geneDef>=90 && s.geneDef<=110 &&
    s.geneSpe>=90 && s.geneSpe<=110;
}
void sendFrame(PvpLink &link,const uint8_t *mac,Frame &f) {
  f.crc=petSlotCrc(&f,offsetof(Frame,crc));
  PvpOutPacket p;
  p.broadcast=!f.to;
  memcpy(p.mac,mac,6);
  p.len=sizeof f;
  memcpy(p.data,&f,sizeof f);
  link.send(p);
}
}

bool Trade::begin(uint8_t index,uint32_t nonce,uint32_t now,int16_t sample) {
  if(active() || !nonce) return false;
  trial=sample!=0;
  j={};
  phase=Search;
  if(!trial && pending()) {
    if(team.store().getBytes("trade",&j,sizeof j)!=sizeof j ||
       j.crc!=petSlotCrc(&j,offsetof(Journal,crc)) || j.index>=TEAM_SIZE ||
       !valid(j.mine) || !valid(j.other) || j.vote<Vote || j.vote>Done) return false;
    phase=j.vote;
  } else {
    if(!trial) {
      // Only a reserve changes hands. The active companion can keep sleeping.
      auto block=team.swapBlock(index,false);
      if(block!=SWAP_OK && block!=SWAP_SLEEPING) return false;
      if(team.favorite(index)) return false;
    }
    j.index=index;
    j.local=nonce;
    j.mine=trial?makeFreshSlot(sample,false,true,nonce,5,6,7):team.slot(index);
    if(!valid(j.mine)) return false;
    size_t n=strlen(j.mine.nick);
    memset(j.mine.nick+n,0,sizeof j.mine.nick-n);
  }
  started=now;
  sent=now-250;
  uint8_t mac[6];
  return radio.start(mac);
}

void Trade::transmit(State s) {
  Frame f{};
  f.magic=PVP_MAGIC;
  f.protocol=trial?0xf2:0xf1;
  f.from=j.local;
  f.to=j.remote;
  f.state=s;
  if(s>=Offer && s<=Vote) {
    f.member=j.mine;
    const char *name=trial?"TEST":team.pet.trainer;
    memcpy(f.trainer,name,strnlen(name,sizeof f.trainer-1));
  }
  sendFrame(radio,j.mac,f);
}

bool Trade::persist(State s) {
  j.vote=s;
  j.crc=petSlotCrc(&j,offsetof(Journal,crc));
  if(!trial && team.store().putBytes("trade",&j,sizeof j)!=sizeof j) {
    phase=Error;
    return false;
  }
  phase=s;
  return true;
}

void Trade::apply() {
  if(!trial) {
    const auto &slot=team.slot(j.index);
    if(slot.uid==j.mine.uid) {
      if(team.hasUid(j.other.uid) || team.pet.uid==j.other.uid || !team.writeSlot(j.index,j.other)) {
        phase=Error;
        return;
      }
    } else if(memcmp(&slot,&j.other,sizeof slot)) {
      phase=Error;
      return;
    }
    // Register the collection entry without a wild catch reward.
    int id=j.other.speciesId-1;
    auto &pet=team.pet;
    pet.dexCaught[id/8]|=1<<(id%8);
    if(j.other.flags&SLOT_FLAG_SHINY) pet.dexShinyReg[id/8]|=1<<(id%8);
    if(team.store().putBytes("dexcgt",pet.dexCaught,sizeof pet.dexCaught)!=sizeof pet.dexCaught ||
       team.store().putBytes("dexsh",pet.dexShinyReg,sizeof pet.dexShinyReg)!=sizeof pet.dexShinyReg) {
      phase=Error;
      return;
    }
  }
  persist(Done);
}

void Trade::finish(State s,uint32_t now) {
  if(!trial && pending() && !team.store().remove("trade")) { phase=Error; return; }
  phase=s;
  finished=now;
  transmit(s);
}

void Trade::receive(const PvpInPacket &p,uint32_t now) {
  Frame f;
  if(p.len!=sizeof f) return;
  memcpy(&f,p.data,sizeof f);
  if(f.magic!=PVP_MAGIC || f.protocol!=(trial?0xf2:0xf1) || !f.from ||
     f.crc!=petSlotCrc(&f,offsetof(Frame,crc))) return;
  if(phase==Search && ((f.state==Search && !f.to) || (f.state==Offer && f.to==j.local))) {
    memcpy(j.mac,p.mac,6);
    j.remote=f.from;
    phase=Offer;
  }
  if(f.to!=j.local || f.from!=j.remote || memcmp(j.mac,p.mac,6)) {
    // After reboot, no journal for that session means either no durable
    // vote, or completion already acknowledged. Done proves both voted.
    if(f.to && f.to!=j.local && (f.state==Vote || f.state==Done)) {
      Frame reply{};
      reply.magic=f.magic;
      reply.protocol=f.protocol;
      reply.from=f.to;
      reply.to=f.from;
      reply.state=f.state==Done?Success:Cancel;
      sendFrame(radio,p.mac,reply);
    }
    return;
  }
  if(f.state==Cancel && phase>=Offer && phase<=Vote) { finish(Cancel,now); return; }
  if(f.state>=Offer && f.state<=Vote && phase>=Offer && phase<=Vote) {
    if(!valid(f.member) || f.member.uid==j.mine.uid ||
       (!trial && (team.hasUid(f.member.uid) || team.pet.uid==f.member.uid))) return;
    if(!j.other.uid) {
      j.other=f.member;
      memcpy(j.name,f.trainer,sizeof j.name);
      j.name[sizeof j.name-1]=0;
      if(trial) confirm();
    }
    if(memcmp(&j.other,&f.member,sizeof j.other)) return;
    if(phase==Ready && f.state>=Ready && !persist(Vote)) return;
    if(phase==Vote && f.state==Vote) persist(Commit);
  }
  if(phase==Vote && f.state==Done) persist(Commit);
  if(phase==Done && (f.state==Done || f.state==Success)) finish(Success,now);
  else if(phase==Success && f.state==Done) transmit(Success);
}

void Trade::confirm() {
  if(phase==Offer && j.other.uid) phase=Ready;
}

void Trade::close() {
  if(!active()) return;
  if(phase==Offer || phase==Ready) { transmit(Cancel); phase=Cancel; }
  radio.stop();
}

void Trade::tick(uint32_t now) {
  if(!active()) return;
  PvpInPacket p;
  for(int n=0;n<12 && radio.receive(p);++n) receive(p,now);
  if(phase==Commit) apply();
  if(phase==Success || phase==Cancel) {
    if(now-finished>1800 && trial) close();
  } else if(now-started>45000) {
    if(trial) close();
    else if(phase<=Ready) finish(Cancel,now);
    else phase=Error;
  }
  if(active() && phase!=Error && now-sent>=200) {
    transmit(phase);
    sent=now;
  }
}
