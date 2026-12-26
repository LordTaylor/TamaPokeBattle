#pragma once
#include <math.h>
#include <stdio.h>
#include "pocket_layout.h"
#include "pocket_font.h"
#include "accessory.h"
#include "companion_id.h"
#include "i18n.h"
#include "world_text.h"
#include "dex.h"

namespace pocket {
constexpr uint16_t rgb(int r,int g,int b) { return ((r>>3)<<11)|((g>>2)<<5)|(b>>3); }
constexpr uint16_t ink=rgb(16,47,67), cream=rgb(255,253,242), gold=rgb(255,211,97);
constexpr uint16_t mint=rgb(132,246,192), ice=rgb(187,223,252), track=rgb(72,100,120), evoRed=rgb(214,48,49);
inline int smaller(int a,int b) { return a<b?a:b; }
inline int larger(int a,int b) { return a>b?a:b; }

inline const Glyph &nextGlyph(const char *&s) {
  unsigned c=(uint8_t)*s++;
  if (c>=32 && c<127) return glyphs[c-32];
  if ((c&224)==192 && (*s&192)==128) c=((c&31)<<6)|(*s++&63);
  for (const auto &g:glyphs) if (g.code==c) return g;
  return glyphs['?'-32];
}

enum Caption { Feed, Nap, Wake, Bath, Card, More, Types, Destination, Slots, Strong, Weak, Even, Record };
inline const char *caption(Caption id) {
  static const char *const text[LANG_COUNT][13]={
    {"Comer","Dormir","Despertar","Bano","Perfil","Ataques","Tipos","A donde?","Huecos","Fuerte","Debil","Normal","Solo registro"},
    {"Feed","Sleep","Wake","Wash","Profile","Moves","Types","Where to?","Free slots","Strong","Weak","Normal","Record only"},
    {"Nourrir","Dormir","Reveil","Laver","Profil","Attaques","Types","Ou aller?","Places","Fort","Faible","Normal","Registre seul"},
    {"Futter","Schlaf","Wecken","Bad","Profil","Angriffe","Typen","Wohin?","Frei","Stark","Schwach","Normal","Nur Eintrag"},
    {"Cibo","Dormi","Sveglia","Bagno","Profilo","Attacchi","Tipi","Dove?","Posti","Forte","Debole","Normale","Solo registro"},
    {"Comer","Dormir","Acordar","Banho","Perfil","Ataques","Tipos","Para onde?","Vagas","Forte","Fraco","Normal","So registro"},
    {"Karm","Śpij","Obudź","Myj","Profil","Ataki","Żywioły","Gdzie ma trafić?","Wolne miejsca","Silny","Słabszy","Zwykły","Tylko wpis w kolekcji"}
  };
  return text[gLang][id];
}
inline const char *backText() {
  static const char *const text[LANG_COUNT]={"Volver","Back","Retour","Zurueck","Indietro","Voltar","Wróć"};
  return text[gLang];
}
inline const char *moveName(uint8_t type,const char *fallback) {
  static const char *const names[]={"","Normalny","Ogień","Woda","Prąd","Trawa","Lód","Walka",
    "Trucizna","Ziemia","Lot","Psychika","Robak","Skała","Duch","Smok","Mrok","Stal","Bajkowy"};
  return gLang==LANG_PL && type<=TYPE_FAIRY ? names[type] : fallback;
}

// Direct RGB565 rendering. All geometry is in the panel's native 466 px coordinates.
struct View {
  uint16_t *fb;
  void span(int x,int y,int w,uint16_t color) {
    if ((unsigned)y>=466) return;
    int end=smaller(x+w,466);
    for (int i=larger(0,x); i<end; ++i) fb[y*466+i]=color;
  }
  void panel(Rect r,int radius,uint16_t color) {
    for (int i=0;i<r.h;++i) {
      int dy=larger(0,radius-1-smaller(i,r.h-1-i));
      int dx=dy ? radius-(int)sqrtf(radius*radius-dy*dy) : 0;
      span(r.x+dx,r.y+i,r.w-2*dx,color);
    }
  }
  void oval(int x,int y,int w,int h,uint16_t color) {
    for (int i=-h;i<=h;++i) {
      int dx=(int)(w*sqrtf(1.f-(float)(i*i)/(h*h)));
      span(x-dx,y+i,2*dx+1,color);
    }
  }
  void label(int cx,int cy,int width,int size,const char *s,uint16_t color=cream) {
    int len=0;
    for (auto p=s;*p;) len+=nextGlyph(p).width;
    if (!len) return;
    size=smaller(size,width*24/len);
    if (!size) return;
    int left=cx-len*size/48, top=cy-14*size/24, advance=0;
    while (*s) {
      auto &g=nextGlyph(s);
      int x0=advance*size/24;
      advance+=g.width;
      int w=advance*size/24-x0;
      for (int j=0;j<size*30/24;++j) {
        if ((unsigned)(top+j)>=466) continue;
        int offset=((2*j+1)*12/size)*g.width;
        for (int i=0;i<w;++i) {
          int x=left+x0+i;
          if ((unsigned)x>=466) continue;
          int k=offset+(2*i+1)*g.width/(2*w);
          int a=(coverage[g.offset+k/2]>>(k%2?0:4))&15;
          if (!a) continue;
          uint16_t &bg=fb[(top+j)*466+x];
          if (a==15) { bg=color; continue; }
          int red=((bg>>11)*(15-a)+(color>>11)*a);
          int blue=((bg&31)*(15-a)+(color&31)*a);
          int green=((bg&0x7e0)*(15-a)+(color&0x7e0)*a);
          bg=((red/15)<<11)|(blue/15)|((green/15)&0x7e0);
        }
      }
    }
  }
  void button(Rect r,const char *s,uint16_t color,int size=19) {
    panel({r.x,r.y+4,r.w,r.h},16,0x08e6);
    panel(r,16,color);
    label(r.cx(),r.cy(),r.w-10,size,s,ink);
  }
  void meter(int cx,int y,int w,int value,int total,uint16_t color) {
    panel({cx-w/2,y,w,9},4,track);
    int fill=smaller(w,value*w/larger(total,1));
    if (fill>0) panel({cx-w/2,y,fill,9},smaller(4,fill/2),color);
  }
  void scene(bool fight,bool night=false) {
    for (int y=0;y<286;++y) {
      int t=y*100/286;
      uint16_t c=night?rgb(21+t/2,45+t/2,81+t/2):
        fight?rgb(248,163+t*73/100,111+t*71/100):rgb(79+t*134/100,192+t/2,226);
      span(0,y,466,c);
    }
    for (int j=0;j<4;++j) {
      const int x[]={51,365,309,134},y[]={117,78,134,57};
      for (int i=0;i<4;i++) oval(x[j]+i*15,y[j],21,10+(i*7)%11,night?0x536e:0xffdb);
    }
    for (int x=0;x<550;x+=86) oval(x,239,99,66+x%43+(x/86%3)*15,night?0x21ea:0x65d4);
    for (int x=0;x<490;x+=34) {
      int y=222+x*13%43;
      oval(x,y,35,62,night?0x1148:0x2c50);
      oval(x,y,29,53,night?0x1a6a:0x4570);
    }
    panel({0,231,466,55},0,night?0x230b:0x96ae);
    for (int i=0;i<80;i++) {
      int y=234+(i*31)%49;
      for (int j=0;j<3;j++) span(i*173%466,y+j,6,night?0x444c:i%3==0?0xffea:0x772f);
    }
    panel({0,286,466,180},0,ink);
  }
  // hat is a "look": HatId in bits 0-2, CompanionId above them.
  // Fit the opaque pixels, including transparent padding on large PMD frames.
  void sprite(const uint8_t *frame,const uint16_t *pal,int w,int h,int cx,int ground,
              int maxW,int maxH,uint8_t hat,int ceiling=78,bool mirror=false,bool flash=false) {
    const Rect in=opaque(frame,w,h);
    if (!in.w) return;
    const int dh=fitHeight(in,maxW,maxH);
    const int dw=larger(1,smaller(maxW,in.w*maxH/in.h));
    place(frame,pal,w,h,in,{cx-dw/2,ground-dh,dw,dh},hat,ceiling,mirror,flash);
  }
  // Another clip of the same creature. It keeps the scale of the standing frame and the middle of
  // the canvas, so a long reach neither shrinks the body nor pushes it aside. The feet stay on the
  // ground: front-facing PMD attacks slide down the canvas and would hang over the names.
  void clip(const uint8_t *frame,const uint16_t *pal,int w,int h,const Rect &standing,int cx,int ground,
            int maxW,int maxH,uint8_t hat,int ceiling,bool mirror,bool flash) {
    const Rect in=opaque(frame,w,h);
    if (!in.w || !standing.w) return;
    const int num=fitHeight(standing,maxW,maxH),den=standing.h;
    const int from=mirror?w-2*(in.x+in.w):2*in.x-w;
    const int dw=larger(1,in.w*num/den),dh=larger(1,in.h*num/den);
    place(frame,pal,w,h,in,{cx+from*num/(2*den),ground-dh,dw,dh},hat,ceiling,mirror,flash);
  }
  static int fitHeight(const Rect &in,int maxW,int maxH) { return larger(1,smaller(maxH,in.h*maxW/in.w)); }
  static Rect opaque(const uint8_t *frame,int w,int h) {
    int x0=w,x1=-1,y0=h,y1=-1;
    for(int y=0;y<h;y++) for(int x=0;x<w;x++) if(frame[y*w+x]!=255) {
      x0=smaller(x0,x); x1=larger(x1,x); y0=smaller(y0,y); y1=larger(y1,y);
    }
    return x1<x0 ? Rect{0,0,0,0} : Rect{x0,y0,x1-x0+1,y1-y0+1};
  }
  // Draws the part "in" of a frame into "out" on the screen, with what the creature wears.
  void place(const uint8_t *frame,const uint16_t *pal,int w,int h,const Rect &in,const Rect &out,
             uint8_t hat,int ceiling,bool mirror,bool flash) {
    const int x0=in.x,y0=in.y,sw=in.w,sh=in.h,left=out.x,top=out.y,dw=out.w,dh=out.h;
    for(int y=0;y<dh;y++) for(int x=0;x<dw;x++) {
      uint8_t index=frame[(y0+y*sh/dh)*w+x0+x*sw/dw];
      if(index==255) continue;
      const uint16_t color=pal[index];
      span(left+(mirror?dw-1-x:x),top+y,1,flash?(uint16_t)(((color>>1)&0x7bef)+0x7bef):color);
    }
    const uint8_t extra=hat>>3;
    hat&=7;
    if (!validHat(hat) && !extra) return;
    HeadAnchor a=findHeadAnchor(frame,w,h);
    if (mirror) a.centerX2=(int16_t)(2*(2*x0+sw)-a.centerX2);
    if (extra) companion(extra,left+(a.centerX2-2*x0)*dw/(2*sw),top+(a.topRow-y0)*dh/sh,a.width*dw/sw,
                         {left,top,dw,dh},ceiling);
    if (!validHat(hat)) return;
    int px=larger(2,smaller(4,a.width*dw*12/(10*sw*HAT_W)));
    int headY=top+(a.topRow-y0)*dh/sh;
    const HatArt &art=hatArt(hat);
    // Keep tall hats below the name or the battle HP panel.
    int room=headY-ceiling;
    px=smaller(px,larger(1,room/(art.height-art.sink)));
    int headX=left+(a.centerX2-2*x0)*dw/(2*sw);
    drawAccessory(hat,headX,headY-(art.height-art.sink)*px,px);
  }
  // Simple shapes instead of a sprite: they need no anchor that the PMD frames do not have.
  void companion(uint8_t id,int headX,int headY,int headW,Rect body,int ceiling) {
    const uint16_t red=rgb(238,69,69);
    const int u=larger(2,smaller(4,headW/12));
    const int right=body.x+body.w+2*u,foot=body.y+body.h;
    if(id==COMP_FLOWER || id==COMP_BOW) {
      const int x=headX+headW/2-u,y=headY+3*u;
      if(id==COMP_FLOWER) {
        for(int i=0;i<4;i++) oval(x+(i==0)*2*u-(i==1)*2*u,y+(i==2)*2*u-(i==3)*2*u,u+1,u+1,rgb(255,140,190));
        oval(x,y,u,u,gold);
      } else {
        for(int s=-1;s<=1;s+=2) for(int i=0;i<=3*u;i++) panel({x+s*i,y-i*2/3,1,i*4/3+1},0,red);
        oval(x,y,u,u,ink);
      }
    } else if(id==COMP_GLASSES) {
      const int r=larger(3,headW/7),y=headY+larger(3*u,headW*2/5);
      for(int s=-1;s<=1;s+=2) {
        oval(headX+s*(r+2),y,r+1,r,ink);
        oval(headX+s*(r+2)-r/3,y-r/3,larger(1,r/3),larger(1,r/4),ice);
      }
      panel({headX-3,y-1,7,2},0,ink);
    } else if(id==COMP_BALLOON) {
      const int y=larger(ceiling+5*u,body.y+2*u);
      panel({right+2*u,y+4*u,1,larger(4,foot-6*u-y)},0,ink);
      oval(right+2*u,y,4*u,5*u,ink);
      oval(right+2*u,y,4*u-1,5*u-1,red);
      oval(right+u,y-2*u,u,u,cream);
    } else if(id==COMP_FLAG) {
      const int y=larger(ceiling,foot-larger(12*u,body.h*3/4));
      panel({right,y,u,foot-y},0,ink);
      panel({right+u,y,7*u,5*u},0,gold);
      panel({right+u,y+2*u,7*u,u},0,red);
    } else if(id==COMP_STAR) {
      const int x=right+u,y=larger(ceiling+4*u,body.y+3*u);
      for(int i=-4*u;i<=4*u;i++) {
        const int w=(4*u-abs(i))*(4*u-abs(i))/(4*u);
        panel({x-w,y+i,2*w+1,1},0,gold);
      }
    }
  }
  void drawAccessory(uint8_t hat,int cx,int top,int px) {
    const HatArt &art=hatArt(hat);
    int left=cx-HAT_W*px/2;
    for(int y=0;y<art.height;y++) for(int x=0;x<HAT_W;x++) {
      uint16_t c=hatPixelColor(art.rows[y][x]);
      if(c) panel({left+x*px,top+y*px,px,px},0,c);
    }
  }
  void homeControls(const char *name,int level,const int values[4],bool sleeping) {
    const bool pl=gLang==LANG_PL;
    char title[48];
    snprintf(title,sizeof title,pl?"%s  -  Poz. %d":"%s  -  Lv. %d",name,level);
    panel({114,30,238,44},22,ink);
    label(233,52,216,21,title);
    const char *names[]={pl?"Sytość":T(S_BAR_FOOD),pl?"Radość":T(S_BAR_JOY),
                         pl?"Energia":T(S_BAR_ENE),pl?"Higiena":T(S_BAR_HYG)};
    for(int i=0;i<4;i++) {
      int x=i%2?365:101,y=125+(i/2)*60;
      panel({x-50,y,100,54},18,ink);
      label(x,y+17,92,16,names[i]);
      meter(x,y+33,74,values[i],100,values[i]<25?gold:mint);
    }
    const char *actions[]={caption(Feed),pl?"Baw się":T(S_PLAY),caption(sleeping?Wake:Nap),caption(Bath),
                           pl?"Walka":T(S_BATTLE),pl?"Drużyna":T(S_TEAM),pl?"Pudełko":T(S_BOX)};
    for(int i=0;i<Profile;i++) {
      uint16_t c=i==Fight?gold:i==Team?mint:i==Box?ice:cream;
      if(sleeping && i<=Fight && i!=Sleep) c=0x94f3;
      button(home[i],actions[i],c,i<4?16:19);
    }
    const Rect &gear=home[Settings],&ask=home[Help];
    for(const Rect &r:{gear,ask}) {
      oval(r.cx(),r.cy()+3,r.w/2,r.h/2,0x08e6);
      oval(r.cx(),r.cy(),r.w/2,r.h/2,ice);
    }
    for(int i=0;i<8;i++) {
      const int dx[]={12,8,0,-8,-12,-8,0,8};
      oval(gear.cx()+dx[i],gear.cy()+dx[(i+6)%8],3,3,ink);
    }
    oval(gear.cx(),gear.cy(),10,10,ink);
    oval(gear.cx(),gear.cy(),4,4,ice);
    label(ask.cx(),ask.cy(),30,26,"?",ink);
    button(home[Profile],"",ice);
    label(245,410,96,17,caption(Card),ink);
    panel({180,402,3,18},0,ink);
    for(int i=0;i<9;i++) {
      span(180-i,400+i,3,ink);
      span(180+i,400+i,3,ink);
    }
  }
  void evolveButton() {
    panel({evolve.x,evolve.y+4,evolve.w,evolve.h},16,0x08e6);
    panel(evolve,16,evoRed);
    label(evolve.cx(),evolve.cy(),evolve.w-10,20,"EVO");
  }
  void fighter(int x,const char *name,int level,int hp,int total,const char *types,bool caught) {
    panel({x-72,72,144,63},16,ink);
    label(x,86,127,18,name);
    char desc[48];
    snprintf(desc,sizeof desc,"%s%d  %s",caught?"+ ":"",level,types);
    label(x,104,132,13,desc,ice);
    meter(x,117,110,hp,total,hp*3<=total?0xfae8:x==133?mint:gold);
    oval(x,249,63,12,0x552c);
  }
  void battleControls(const BattleRuntime &run,bool plain,const char *typeA,const char *typeB,
                      const char *message,int damage) {
    bool pl=gLang==LANG_PL;
    char text[64];
    snprintf(text,sizeof text,pl?"Runda %u":T(S_ROUND_SHORT_FMT),run.round+1);
    label(233,37,206,20,text,ink);
    if (*message) {
      if(damage) snprintf(text,sizeof text,"%s  -%d HP",message,damage);
      else snprintf(text,sizeof text,"%s",message);
      label(233,60,282,15,text,ink);
    }
    panel(menu,15,ink);
    label(233,201,88,16,caption(plain?Types:More),gold);
    Move row[3];
    int count=moves(run.player,plain,row);
    for(int i=0;i<count;i++) {
      Rect r=row[i].rect;
      BattleAction action=row[i].action;
      uint8_t t=battleMoveType(run.player,action);
      int pct=battleTypeEffectPct(t,run.enemy.type1,run.enemy.type2);
      const char *name=battleIsTypeAttack(action)?moveName(t,i?typeB:typeA):
        action==BATTLE_ATTACK_QUICK?T(S_QUICK_ATTACK):action==BATTLE_ATTACK_HEAVY?T(S_HEAVY_ATTACK):T(S_ATTACK);
      const char *hint=caption(pct>100?Strong:pct<100?Weak:Even);
      if(pl && (t==TYPE_WATER || t==TYPE_GRASS || t==TYPE_GROUND || t==TYPE_ROCK || t==TYPE_FIGHTING))
        hint=pct>100?"Silna":pct<100?"Słabsza":"Zwykła";
      snprintf(text,sizeof text,"%s  %+d%%",hint,pct-100);
      button(r,"",pct>100?mint:pct<100?ice:cream);
      label(r.cx(),295,r.w-12,23,name,ink);
      label(r.cx(),324,r.w-12,17,text,ink);
    }
    button(dodge,pl?"Unik":T(S_DODGE),cream);
    snprintf(text,sizeof text,"%s %u",pl?"Odpocznij":T(S_REST),run.restUsesLeft);
    button(rest,text,run.restUsesLeft?cream:ice,16);
    label(233,433,120,16,pl?"Uciekaj":T(S_RUN_BATTLE));
  }
  void caughtControls(const char *name,int freeSlots,bool boxRoom=false,bool failed=false) {
    char text[64];
    const bool pl=gLang==LANG_PL;
    snprintf(text,sizeof text,"%s %s!",pl?"Złapano":T(S_CAUGHT_OK),name);
    panel({95,49,276,49},22,ink);
    label(233,73,253,23,text,gold);
    for(int i=0;i<4;i++) {
      int x[]={121,335,136,319},y[]={156,201,218,130};
      for(int j=-12;j<=12;j++) {
        int a=12/(1+abs(j));
        span(x[i]-a,y[i]+j,2*a+1,0xffed);
      }
    }
    oval(233,246,82,12,0x552c);
    label(233,267,318,20,failed?T(S_PBX_FAILED):!freeSlots && !boxRoom?W(W_NO_ROOM):caption(Destination),ink);
    button(keep,freeSlots?(pl?"Do drużyny":T(S_TEAM)):boxRoom?T(S_PBX_TITLE):T(S_TEAM_FULL),freeSlots||boxRoom?gold:0x94f3,22);
    button(collect,caption(Record),mint,21);  // nie "pudelko": stworek nie zostaje, zostaje wpis
    snprintf(text,sizeof text,"%s: %d",caption(Slots),freeSlots);
    label(233,429,216,14,text);
  }
};
}
