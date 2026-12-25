#include <cassert>
#include <cstdio>
#include <vector>
#include "battle_anim.h"
#include "pet_motion.h"
#include "pocket_ui.h"

using namespace battle_anim;

static void timeline() {
  Round idle;
  assert(!idle.active(0) && !idle.active(5000) && idle.pose(Player,0).clip==Stand && idle.pose(Rival,9).dx==0);

  // Both strike: the player first, then the rival. The start is close to the millis() wrap.
  const uint32_t at=0xffffff80u;
  Round both;
  both.begin({true,true},{true,true},at);
  assert(both.length()==2*BLOW_MS);
  for (uint32_t t=0;t<2*BLOW_MS;t++) {
    const Side by=t<BLOW_MS?Player:Rival, other=by==Player?Rival:Player;
    const uint32_t now=at+t, inBlow=t%BLOW_MS;
    assert(both.active(now) && both.striker(now)==by);
    const Pose a=both.pose(by,now), b=both.pose(other,now);
    assert(a.clip==Strike && a.at<1000 && a.dx>=0 && a.dx<=LUNGE_PX && !a.flash);
    assert(b.clip==(inBlow<IMPACT_MS?Stand:Flinch) && b.at<1000);
    assert(b.dx>=-RECOIL_PX && b.dx<=RECOIL_PX);
    if (inBlow<IMPACT_MS) assert(!b.flash && !b.dx);
  }
  assert(both.pose(Rival,at+IMPACT_MS).flash);
  assert(!both.active(at+2*BLOW_MS) && both.pose(Rival,at+2*BLOW_MS).clip==Stand);

  // Resting or dodging: only the rival strikes, at once. A blocked blow makes the target step back.
  Round one;
  one.begin({false,false},{true,false},10);
  assert(one.length()==BLOW_MS && one.striker(10)==Rival && one.pose(Rival,10).clip==Strike);
  int furthest=0;
  for (uint32_t t=0;t<BLOW_MS;t++) {
    const Pose p=one.pose(Player,10+t);
    assert(p.clip==Stand && !p.flash && p.dx<=0 && p.dx>=-EVADE_PX);
    if (p.dx<furthest) furthest=p.dx;
  }
  assert(furthest==-EVADE_PX);
  Round none;
  none.begin({},{},10);
  assert(!none.active(10));
}

// Creatures without a walking or sleeping clip hop and breathe instead.
static void motion() {
  using namespace pet_motion;
  int highest=0,deepest=0;
  for (uint32_t t=0;t<2*BREATH_MS;t++) {
    const int up=hop(t,12), in=breath(t);
    assert(up>=0 && up<=12 && in>=0 && in<=4);
    assert(hop(t+1,12)-up<=1 && up-hop(t+1,12)<=1 && breath(t+1)-in<=1 && in-breath(t+1)<=1);
    highest=pocket::larger(highest,up); deepest=pocket::larger(deepest,in);
  }
  assert(highest==12 && deepest==4 && !hop(0,12) && !hop(HOP_MS,12) && !breath(0));
  assert(hop(0xffffffffu,12)>=0 && breath(0xffffffffu)>=0);
}

static uint16_t screen[466*466];
static pocket::Rect drawn() {
  pocket::Rect r{466,466,0,0};
  int x1=-1,y1=-1;
  for (int i=0;i<466*466;i++) if (screen[i]) {
    r.x=pocket::smaller(r.x,i%466); x1=pocket::larger(x1,i%466);
    r.y=pocket::smaller(r.y,i/466); y1=pocket::larger(y1,i/466);
  }
  if (x1<0) return {0,0,0,0};
  r.w=x1-r.x+1; r.h=y1-r.y+1;
  return r;
}
static void clear() { for (auto &c:screen) c=0; }

// A body of 10x20 that reaches 20 px to the right while it strikes.
static void drawing() {
  const uint16_t pal[]={0xf800,0x07e0};
  std::vector<uint8_t> stand(20*24,255), reach(60*24,255);
  for (int y=2;y<22;y++) for (int x=0;x<10;x++) stand[y*20+5+x]=reach[y*60+25+x]=0;
  for (int x=35;x<55;x++) reach[10*60+x]=1;
  pocket::View v{screen};
  const auto standing=pocket::View::opaque(stand.data(),20,24);
  assert(standing.x==5 && standing.y==2 && standing.w==10 && standing.h==20);

  clear();
  v.sprite(stand.data(),pal,20,24,200,249,110,100,0);
  const auto a=drawn();
  assert(a.h==100 && a.w==50 && a.y+a.h==249 && a.cx()==200);

  clear();
  v.clip(reach.data(),pal,60,24,standing,200,249,110,100,0,136,false,false);
  auto b=drawn();
  assert(b.x==a.x && b.y==a.y && b.h==a.h && b.w==150);  // same body, longer arm

  clear();
  v.clip(reach.data(),pal,60,24,standing,200,249,110,100,0,136,true,true);
  b=drawn();
  assert(b.x+b.w==a.x+a.w && b.y==a.y && b.w==150);      // mirrored: the arm reaches left
  assert(screen[(a.y+5)*466+200]==(uint16_t)(((pal[0]>>1)&0x7bef)+0x7bef));

  // Out of the screen on both sides: nothing may be written past the buffer.
  v.clip(reach.data(),pal,60,24,standing,460,249,110,100,0,136,false,false);
  v.clip(reach.data(),pal,60,24,standing,5,30,110,100,0,136,true,false);
  std::vector<uint8_t> empty(20*24,255);
  clear();
  v.clip(empty.data(),pal,20,24,standing,200,249,110,100,0,136,false,false);
  v.sprite(empty.data(),pal,20,24,200,249,110,100,0);
  assert(drawn().w==0);
}

int main() {
  timeline();
  motion();
  drawing();
  puts("battle_anim_tests: OK");
}
