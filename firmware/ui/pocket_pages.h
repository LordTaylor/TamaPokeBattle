#pragma once
#include "species.h"
#include "pocket_ui.h"
#include <string.h>

namespace pages {
using namespace pocket;
constexpr Rect catchNow{113,386,114,49},leave{239,386,114,49},closeResult{146,386,174,49};
// The whole dark bar at the bottom belongs to these three.
constexpr WideButton left{{119,398,51,39},{0,392,173,74}}, right{{296,398,51,39},{293,392,173,74}};
constexpr WideButton back{{177,398,112,39},{173,392,120,74}};
constexpr Rect details{91,329,284,48}, help{116,392,110,45}, save{240,392,110,45};
constexpr Rect region{83,79,146,42}, filter{237,79,146,42};
constexpr Rect bag{100,332,266,49}, claim{96,236,274,58};
constexpr uint8_t minutes[]={15,30,60};
constexpr Rect item(int i) {return {56+182*(i%2),133+105*(i/2),172,89};}
constexpr Rect site(int i) {return {59+i*118,103,112,52};}
constexpr Rect trip(int i) {return {53+i*122,190,116,94};}
constexpr Rect key(int i) {
  int w=i>=24?51:62;
  return {233-3*w+i%6*w,i/6*52+126,w-4,47};
}
constexpr Rect cell(int i) {return {97+i%4*69,130+i/4*65,65,61};}
constexpr Rect food(int i) {return {70+i*83,272,77,80};}
template<class Layout> int hit(int x,int y,int n,Layout layout) {return nearest(x,y,n,layout);}
inline void paper(View &v) {
  v.scene(false);
  v.panel({18,73,430,344},55,0x552c);
  v.panel({18,69,430,342},55,cream);
}
inline void heading(View &v,const char *s) {
  v.panel({106,30,254,45},21,ink);
  v.label(233,52,237,23,s);
}
inline void nav(View &v,bool prev=true,bool next=true,const char *label=nullptr) {
  v.panel({0,396,466,70},0,ink);
  if(prev) v.button(left,"<",ice,25);
  if(next) v.button(right,">",ice,25);
  v.button(back,label?label:backText(),mint,18);
}
inline void helpPage(View &v,const char *title,const char *const *lines,int page,int total) {
  paper(v);
  heading(v,title);
  for(int i=0;i<6;i++) {
    int y=103+i*43;
    if(i%2==0) v.panel({53,y-18,360,38},15,0xe739);
    v.label(233,y, i==0?339:352,19,lines[i],ink);
  }
  char n[18];
  snprintf(n,sizeof n,"%d / %d",page+1,total);
  v.label(233,363,175,19,n,track);
  nav(v,page>0,page+1<total);
}
inline void keyboard(View &v,const char *title,const char *name,const char *letters) {
  v.scene(false);
  heading(v,title);
  v.panel({90,80,286,40},17,cream);
  v.label(233,100,263,24,*name?name:"_",ink);
  for(int i=0;i<30;i++) {
    char c[2]={i<28?letters[i]:char(0),0};
    v.button(key(i),i==28?"<-":i==29?"OK":c,i==28?gold:i==29?mint:cream,21);
  }
}
// The game menu: a picture and a name for each game. icon(i,x,y) draws one about 40 px high.
constexpr Rect game(int i) {return {68+173*(i%2),90+94*(i/2),157,86};}
template<class Icon> void games(View &v,const char *const names[6],Icon icon) {
  v.scene(false);
  heading(v,gLang==LANG_PL?"W co gramy?":T(S_PLAY));
  const uint16_t colors[]={gold,mint,ice,cream,0xfdb8,rgb(255,150,90)};
  for(int i=0;i<6;i++) {
    const Rect r=game(i);
    v.button(r,"",colors[i]);
    icon(i,r.cx(),r.y+31);
    v.label(r.cx(),r.y+69,r.w-12,19,names[i],ink);
  }
  nav(v,false,true);
}
constexpr int MORE=3;
constexpr Rect moreGame(int i) {return {83,96+96*i,300,84};}
template<class Icon> void moreGames(View &v,const char *const names[MORE],Icon icon) {
  v.scene(false);
  heading(v,gLang==LANG_PL?"W co gramy?":T(S_PLAY));
  const uint16_t colors[]={cream,ice,gold};
  for(int i=0;i<MORE;i++) {
    v.button(moreGame(i),"",colors[i]);
    icon(i,130,moreGame(i).cy());
    v.label(262,moreGame(i).cy(),205,25,names[i],ink);
  }
  nav(v,true,false);
}

// Keep the original text boxes in animated scenes and information rows.
// Fit the proportional font to their width and the chord of the round panel.
struct Typography {
  uint16_t *pixels=nullptr;
  int x=0,y=0,scale=2;
  uint16_t color=ink;
  void setCursor(int px,int py) {x=px;y=py;}
  void setTextSize(int s) {scale=s;}
  void setTextColor(uint16_t c) {color=c;}
  void print(const char *s) {
    if(!pixels || !s || !*s) return;
    int width=(int)strlen(s)*6*scale;
    int cy=y+scale*4;
    int dy=abs(cy-233)+4*scale;
    if(dy>=233) return;
    int hw=(int)sqrtf(233*233-dy*dy)-3;
    int w=smaller(2*hw,larger(width,scale==1?11:17));
    if(w<1) return;
    int cx=larger(233-hw+w/2,smaller(233+hw-w/2,x+width/2));
    View v{pixels};
    uint16_t fg=color==UI_INK?ink:color==UI_TRACK?track:color;
    if(scale==3 && y>=30 && y<=49 && abs(cx-233)<4) {
      heading(v,s);
    } else {
      v.label(cx,cy,w,scale==1?12:scale*9,s,fg);
    }
    x+=width;
  }
};
}
