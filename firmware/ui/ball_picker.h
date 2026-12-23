#pragma once
#include "pocket_ui.h"

namespace balls {
using namespace pocket;
constexpr Rect regions[]={{78,104,310,61},{78,174,310,61},{78,244,310,61},{78,314,310,61}};
constexpr Rect accept{76,343,148,48}, cancel{242,343,148,48};
constexpr Rect sortBox{296,75,97,40}, prev{76,344,94,46}, next{296,344,94,46};
constexpr Rect filterBox{73,75,97,40};      // lustro sortBox
constexpr Rect favorite{328,90,60,54};      // serce obok portretu
constexpr Rect releaseActive{173,300,120,30};  // profile card: release the active companion
inline Rect tile(int i) {
  return {i<3?48+i*126:111+(i-3)*126,i<3?123:232,118,102};
}
inline Rect orb(int i,bool starter) {
  return starter ? Rect{65+114*i,218,108,94} : Rect{31+68*i,231,64,68};
}
inline int pick(int x,int y,bool starter) {
  for(int i=0;i<(starter?3:6);++i) if(orb(i,starter).hit(x,y)) return i;
  return -1;
}
inline int boxIndex(int x,int y) {
  for(int i=0;i<5;++i) if(tile(i).hit(x,y)) return i;
  return -1;
}
inline void ball(View &v,int x,int y,int r,uint16_t cap,bool selected=false) {
  if(selected) v.oval(x,y,r+5,r+5,gold);
  v.oval(x,y,r,r,ink);
  v.oval(x,y,r-3,r-3,cream);
  for(int i=1;i<=r-3;++i) {
    int w=(int)sqrtf((r-3)*(r-3)-i*i);
    v.span(x-w,y-i,2*w+1,cap);
  }
  v.oval(x-r/3,y-r/2,r/5,r/9,cream);
  v.panel({x-r,y-2,2*r,5},0,ink);
  v.oval(x,y,r/3,r/3,ink);
  v.oval(x,y,r/3-3,r/3-3,selected?gold:cream);
}
// The SD gallery stores indexed pixels with 0xff as its transparent index.
inline void portrait(View &v,const uint8_t *b,int cx,int cy,int size,bool silhouette=false) {
  if(!b || !b[0] || !b[1]) { v.label(cx,cy,size,24,"?",ink); return; }
  int w=b[0],h=b[1];
  const uint8_t *pal=b+3,*data=pal+2*b[2];
  int l=w,t=h,r=-1,bottom=-1;
  for(int y=0;y<h;y++) for(int x=0;x<w;x++) {
    if(data[y*w+x]==255) continue;
    l=smaller(l,x); r=larger(r,x); t=smaller(t,y); bottom=larger(bottom,y);
  }
  if(r<0) return;
  int sw=r-l+1,sh=bottom-t+1,s=larger(sw,sh);
  int dw=sw*size/s,dh=sh*size/s;
  for(int y=0;y<dh;++y) for(int x=0;x<dw;++x) {
    int k=data[(t+y*sh/dh)*w+l+x*sw/dw];
    if(k==255 || k>=b[2]) continue;
    v.span(cx-dw/2+x,cy-dh/2+y,1,silhouette?ink:(pal[2*k]|(pal[2*k+1]<<8)));
  }
}
inline void stage(View &v,const char *title,const char *name,const uint8_t *thumb) {
  v.scene(false);
  v.panel({102,33,262,39},18,ink);
  v.label(233,52,244,23,title);
  v.oval(233,171,89,13,0x354c);
  portrait(v,thumb,233,124,94);
  v.panel({80,181,306,35},16,ink);
  v.label(233,198,290,20,name,gold);
}
inline void slot(View &v,int i,bool starter,bool selected,bool full,const uint8_t *thumb) {
  Rect r=orb(i,starter);
  int x=r.cx(),y=r.cy()-(selected?5:0);
  int radius=starter?37:25;
  if(!full) {
    v.oval(x,y,radius,radius,track);
    v.oval(x,y,radius-3,radius-3,ice);
    v.label(x,y,36,21,"+",track);
    return;
  }
  ball(v,x,y,radius,rgb(238,69,69),selected);
  if(thumb) {
    v.oval(x,y,radius-6,radius-6,ink);
    v.oval(x,y,radius-9,radius-9,cream);
    portrait(v,thumb,x,y,starter?44:26);
  } else v.label(x,y,26,15,"?",ink);
}
inline void heart(View &v,int cx,int cy,int size,uint16_t color) {
  int r=larger(2,size/4);
  v.oval(cx-r,cy-r/2,r,r,color);
  v.oval(cx+r,cy-r/2,r,r,color);
  v.panel({cx-r,cy-r/2,2*r+1,r/2},0,color);  // srodek miedzy lukami
  int h=r*2;
  for(int i=0;i<=h;++i) {
    int w=2*r*(h-i)/h;
    v.span(cx-w,cy+i,2*w+1,color);
  }
}
constexpr uint16_t heartRed=rgb(238,69,69);
inline void favoriteButton(View &v,bool on) {
  v.panel(favorite,16,ink);
  heart(v,favorite.cx(),favorite.cy()-3,32,cream);
  heart(v,favorite.cx(),favorite.cy()-3,on?26:24,on?heartRed:ink);
}
// Przycisk akcji nieodwracalnej: pasek pokazuje, ile jeszcze trzymac palec.
inline void holdButton(View &v,Rect r,const char *label,int percent) {
  v.button(r,"",0xfacf);
  v.label(r.cx(),r.cy()-6,r.w-10,18,label,ink);
  v.meter(r.cx(),r.y+r.h-15,r.w-24,percent,100,ink);
}
inline void footer(View &v) {
  v.button({153,403,160,40},gLang==LANG_PL?"Wróć":T(S_BACK),ice,18);
}
inline void entry(View &v,int i,const uint8_t *thumb,const char *name,const char *types,bool raised,bool liked=false) {
  Rect r=tile(i);
  v.panel(r,17,cream);
  portrait(v,thumb,r.cx(),r.y+28,46);
  v.label(r.cx(),r.y+64,110,16,name,ink);
  v.label(r.cx(),r.y+85,110,14,types,track);
  if(raised) v.label(r.x+15,r.y+17,24,20,"*",ink);
  if(liked) heart(v,r.x+r.w-16,r.y+15,16,heartRed);
}
}
