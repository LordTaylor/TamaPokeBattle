#pragma once
#include "east_blue.h"
#include "east_blue_assets.h"
#include "pocket_ui.h"

namespace east {
using namespace pocket;
enum Clip { Thumb, Idle, Walk, Attack };
inline int word(const uint8_t *p) { return p[0]+256*p[1]; }
// EB01: little-endian clip offsets, frame count, RGB565 palette and indexed frames.
inline const uint8_t *clip(int id, Clip pose) {
  const auto p = assets+4+4*(4*id+pose);
  return assets+word(p)+65536*word(p+2);
}
inline void sprite(View &v,int id,Clip pose,uint32_t ms,int x,int feet,int scale,bool flip=false) {
  const auto data=clip(id,pose), colors=data+2;
  auto p=colors+2*data[1];
  while (true) {
    for (int i=0;i<data[0];++i) {
      int w=p[0],h=p[1],pivot=p[2],duration=word(p+3);
      p+=5;
      if (ms<(unsigned)duration || (pose==Attack && i==data[0]-1)) {
        for (int row=0;row<h;++row) for (int col=0;col<w;++col) {
          int index=*p++;
          if (!index) continue;
          int left=x+(flip ? pivot-col-1 : col-pivot)*scale;
          for (int k=0;k<scale;++k)
            v.span(left,feet+(row-h)*scale+k,scale,word(colors+2*index));
        }
        return;
      }
      ms-=duration;
      p+=w*h;
    }
    p=colors+2*data[1];
  }
}
constexpr Rect go{116,332,234,54};
constexpr Rect portrait(int i) { return {39+56*i,255,52,62}; }
constexpr Rect moves[]={{49,268,180,57},{237,268,180,57},{80,332,149,50},{237,332,149,50}};
inline void tap(Voyage &s,int x,int y,uint8_t roll,uint32_t now) {
  if (s.mode==Fight) {
    constexpr BattleAction actions[]={BATTLE_ATTACK_TYPE_A,BATTLE_ATTACK_TYPE_B,BATTLE_DODGE,BATTLE_REST};
    for (int i=0;i<4;i++) if (moves[i].hit(x,y)) s.play(actions[i],roll,now);
    return;
  }
  if (s.mode==Pick) for (int i=0;i<count;i++) if (portrait(i).hit(x,y)) s.hero=i;
  if (go.hit(x,y)) s.advance();
}
inline void sea(View &v) {
  v.scene(false);
  for (int y=166;y<466;y++) v.span(0,y,466,rgb(12,155-(y-166)/3,188-(y-166)/4));
  for (int i=0;i<40;i++) v.span(i*103%466,171+i*37%211,12+i%21,0x6e5c);
  for (int i=0;i<5;i++) v.panel({0,218+i*9,466,8},0,(i%2)?0xcd47:0xe60e);
}
inline void health(View &v,int x,const char *name,int hp,int full) {
  char line[36];
  snprintf(line,sizeof line,"%s  %d",name,hp);
  v.panel({x-81,75,162,52},18,ink);
  v.label(x,92,145,20,line);
  v.panel({x-66,108,132,9},4,track);
  for (int i=0;i<7 && hp;i++) v.span(x-66,109+i,larger(1,hp*132/full),hp*4>full?mint:gold);
}
constexpr Rect recruit{80,332,166,54}, duel{254,332,132,54};
inline void draw(View &v,Voyage &s,uint32_t now,bool starter=false,const char *teamLabel=nullptr) {
  s.tick(now);
  bool pl=gLang==LANG_PL;
  const auto &f=crew[s.form()];
  char line[64];
  sea(v);
  v.panel({141,26,184,42},19,ink);
  if (s.mode==Pick) {
    v.label(233,47,165,25,"East Blue",gold);
    v.oval(141,228,58,8,0x9be5);
    sprite(v,s.hero,Walk,now%((uint32_t)clip(s.hero,Walk)[0]*130),141,228,2);
    v.panel({203,88,175,130},21,ink);
    v.label(290,111,155,25,f.name,gold);
    if (starter) snprintf(line,sizeof line,"%s",pl?"Podopieczny":"Companion");
    else snprintf(line,sizeof line,"HP %u   ATK %u",beginBattleRuntime(f.stats,f.stats).playerMaxHp,f.stats.atk);
    v.label(290,147,153,19,line);
    if (starter) snprintf(line,sizeof line,"%s",s.hero==chopper?(pl?"3 ewolucje":"3 evolutions"):(pl?"Poziom 1":"Level 1"));
    else snprintf(line,sizeof line,"DEF %u   %s %u",f.stats.def,pl?"SZY":"SPD",f.stats.spe);
    v.label(290,182,154,19,line,mint);
    for (int i=0;i<count;i++) {
      auto r=portrait(i);
      v.panel(r,14,i==s.hero?gold:cream);
      sprite(v,i,Thumb,0,r.x+26,306,1);
    }
    if (starter) v.button(go,pl?"Wybieram":"Choose",gold,24);
    else if (teamLabel) {
      v.button(recruit,teamLabel,mint,19);
      if (s.waiting()) snprintf(line,sizeof line,"%s %d/%d",pl?"Walka":"Fight",s.stage+1,count-1);
      else snprintf(line,sizeof line,"%s",pl?"Walka":"Fight");
      v.button(duel,line,gold,s.waiting()?18:20);
    } else v.button(go,pl?"Wyrusz":"Set sail",gold,24);
    return;
  }
  if (s.evolving()) {
    int next=formAt(s.hero,s.stage+1);
    v.label(233,47,165,21,pl?"Przemiana!":"New form!",gold);
    v.oval(233,246,73,11,0x9be5);
    sprite(v,next,Walk,now%(clip(next,Walk)[0]*130u),233,246,3);
    v.panel({91,266,284,54},20,ink);
    v.label(233,293,260,25,crew[next].name,gold);
    v.button(go,pl?"Dalej":"Next",mint,24);
    return;
  }
  const auto &b=s.battle;
  snprintf(line,sizeof line,"East Blue  %d/%d",s.stage+1,count-1);
  v.label(233,47,162,21,line,gold);
  health(v,147,f.name,b.playerHp,b.playerMaxHp);
  health(v,319,crew[s.rival()].name,b.enemyHp,b.enemyMaxHp);
  uint32_t dt=now-s.started;
  for (int i=0;i<2;i++) {
    int id=i?s.rival():s.form();
    bool attacking=s.animating && (i ? (s.turn.enemyDamage || s.turn.playerDodged) : s.turn.playerMoveType);
    int lunge=attacking ? smaller(dt,900-dt)/(id==0?12:6) : 0;
    int x=i?343-lunge:123+lunge;
    v.oval(x,253,48,7,0x9be5);
    sprite(v,id,attacking?Attack:Idle,attacking?dt:now%((uint32_t)clip(id,Idle)[0]*320),x,253,2,i);
  }
  if (s.mode==Result) {
    v.panel({86,271,294,51},20,ink);
    v.label(233,296,270,24,s.complete()?(pl?"East Blue zdobyte!":"East Blue cleared!") :
      s.turn.playerWon?(pl?"Wygrana!":"Victory!"):(pl?"Rewanż?":"Rematch?"),gold);
    v.button(go,s.complete()?(pl?"Wybór":"Roster"):s.turn.playerWon?(pl?"Dalej":"Next"):(pl?"Spróbuj":"Retry"),mint,23);
    return;
  }
  for (int i=0;i<2;i++) {
    int pct=battleTypeEffectPct(battleTypeMove(f.stats,i),b.enemy.type1,b.enemy.type2);
    auto r=moves[i];
    v.panel(r,18,pct>100?mint:pct==100?cream:ice);
    v.label(r.x+90,286,155,20,pl?f.pl[i]:f.en[i],ink);
    snprintf(line,sizeof line,"%d%%",pct);
    v.label(r.x+90,310,134,17,line,ink);
  }
  v.button(moves[2],pl?"Unik":"Dodge",ice,20);
  snprintf(line,sizeof line,"%s x%u",s.hero==chopper?(pl?"Lecz":"Heal"):(pl?"Odpocznij":"Rest"),b.restUsesLeft);
  v.button(moves[3],line,b.restUsesLeft?gold:ice,18);
}
}
