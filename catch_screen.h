#pragma once
#include "catch_ring.h"
#include "pocket_ui.h"

namespace catchui {
inline void band(pocket::View &v,int inner,int outer,uint16_t color) {
  for(int y=-outer;y<=outer;++y) {
    int w=(int)sqrtf(outer*outer-y*y);
    int h=abs(y)<inner?(int)sqrtf(inner*inner-y*y):0;
    v.span(233-w,220+y,w-h+1,color);
    v.span(233+h,220+y,w-h+1,color);
  }
}
inline void draw(pocket::View &v,const CatchRing &game,uint32_t now,const char *name) {
  int radius=game.radiusAt(now);
  uint32_t elapsed=now-game.start;
  static const char *const text[LANG_COUNT][4]={
    {"Toca en la zona","YA!","Espera...","Tarde"},
    {"Tap inside the band","TAP NOW!","Wait...","Too late"},
    {"Touche dans la zone","VITE !","Attends...","Trop tard"},
    {"Tippe im Zielring","JETZT!","Warte...","Zu spaet"},
    {"Tocca nella zona","ORA!","Aspetta...","Tardi"},
    {"Toca na faixa","AGORA!","Espera...","Tarde"},
    {"Dotknij, gdy koło trafi w pas","TERAZ!","Poczekaj...","Za późno"}
  };
  auto words=text[gLang];
  bool ready=game.inside(radius);
  int outer=game.center+game.halfWidth,inner=game.center-game.halfWidth;
  v.panel({0,0,466,466},0,pocket::ink);
  v.label(233,39,212,20,name,pocket::cream);
  v.oval(233,220,inner-5,inner-5,0x1a6c);
  v.oval(233,259,44,8,0x1149);
  band(v,inner,outer,ready?0x058e:0x2493);
  band(v,inner-2,inner,pocket::mint);
  band(v,outer,outer+2,pocket::mint);
  // Four permanent brackets mark the target even without colour perception.
  for(int sign : {-1,1}) {
    int x=233+sign*game.center,y=220+sign*game.center;
    v.panel({x-game.halfWidth,218,game.halfWidth*2+1,5},1,pocket::cream);
    v.panel({231,y-game.halfWidth,5,game.halfWidth*2+1},1,pocket::cream);
  }
  band(v,radius-5,radius+5,0x0864);
  band(v,radius-3,radius+3,pocket::gold);
  constexpr int bottom=390;
  v.panel({131,bottom-21,204,42},18,ready?pocket::gold:0x1a6c);
  v.label(233,bottom,185,ready?26:19,words[ready?1:(elapsed>2000 && radius<inner)?3:2],ready?pocket::ink:pocket::cream);
  v.label(233,426,236,16,words[0],pocket::cream);
  v.meter(233,440,134,elapsed<game.durationMs?game.durationMs-elapsed:0,game.durationMs,pocket::mint);
}
}
