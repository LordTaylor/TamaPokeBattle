#pragma once
#include "snacks.h"
#include "pocket_pages.h"

namespace snacks {
using namespace pocket;
constexpr Rect tile(int i) {return {62+177*(i%2),94+147*(i/2),165,139};}
constexpr Rect prev{113,394,60,44}, next{293,394,60,44}, close{178,394,110,44};
inline void dish(View v,int id,int x,int y) {
  constexpr uint16_t jam=0xed2d, pink=0xfbd4, white=0xffff;
  v.oval(x,y+21,46,9,0xc658);
  v.oval(x,y+17,46,10,white);
  if(id==Muffin){
    for(int j=0;j<20;j++)v.span(x-26+j/4,y+6+j,52-j/4*2,j%5?0x9b58:0xfbd9);
    v.oval(x,y+4,35,20,0xa364);
    v.oval(x,y,34,19,0xfced);
    v.oval(x,y-5,33,16,pink);
    for(int k=-2;k<=2;k++)v.oval(x+k*12,y+4,7,k%2?7:11,pink);
    v.oval(x,y-18,11,10,jam);v.oval(x-3,y-21,3,3,white);
    for(int k=0;k<6;k++)v.panel({x-24+9*k,y-7+k%3*5,6,3},1,k%2?gold:0x2515);
  } else if(id==Onigiri){
    for(int j=0;j<47;j++){
      int w=7+j*3/5;
      v.span(x-w,y-26+j,2*w,ink);
      if(j>=3 && j<44)v.span(x-w+3,y-26+j,2*w-6,white);
    }
    v.panel({x-10,y-1,21,22},3,0x1268);
    for(int k=-1;k<=1;k++)v.oval(x+7*k,y-13+k%2*4,2,2,0xce38);
  } else if(id==Poffin){
    for(int side:{-1,1}){
      int cx=x+side*22;
      v.oval(cx,y+3,24,21,0x9a84);
      v.oval(cx,y,22,19,side<0?pink:0xff2a);
      v.oval(cx-6,y-6,7,4,white);
      v.oval(cx+4,y-15,9,6,side<0?jam:0x442f);
      for(int k=-1;k<=1;k++)v.oval(cx+8*k,y+6-k%2*3,2,2,0x9a84);
    }
  } else {
    v.panel({x-18,y-16,36,43},10,0x02d0);
    v.panel({x-15,y-14,30,38},9,ice);
    v.panel({x-13,y-5,26,27},7,0x34df);
    v.panel({x-9,y-23,18,11},2,ice);
    v.panel({x-12,y-29,24,9},3,0x1272);
    v.panel({x-10,y-10,4,20},2,white);
    v.oval(x+4,y+7,4,5,white);
  }
}
template<class LegacyIcon>
void draw(View v,bool berries,bool known,int fav,uint8_t energy,uint8_t cap,LegacyIcon icon){
  v.scene(false,true);
  pages::heading(v,berries?W(W_BERRIES):W(W_SNACKS));
  const char *names[]={"Buddy-Buddy Poffin","Onigiri",W(W_MUFFIN),W(W_WATER_DRINK)};
  const char *old[]={T(S_BERRY_RED),T(S_BERRY_BLUE),T(S_BERRY_GREEN),W(W_SWEET)};
  for(int i=0;i<4;i++){
    auto r=tile(i); int x=r.cx(),y=r.y;
    bool loved=berries && known && fav==i && i<3;
    v.panel(r,23,loved?gold:cream);
    if(berries)icon(i,x,y+39);else dish(v,i,x,y+39);
    v.label(x,y+79,148,21,berries?old[i]:names[i],ink);
    Recipe a=berries?(i==3?Recipe{10,12,0}:loved?Recipe{35,10,0}:Recipe{25,0,0}):recipes[i];
    a.energy=energyGain(energy,a.energy,cap);  // the tile promises only what the pet will get
    char line[52];
    snprintf(line,sizeof line,"%s +%d",a.food?W(W_SATIETY):W(W_POWER_FOOD),a.food?a.food:a.energy);
    v.label(x,y+102,145,16,line,ink);
    line[0]=0;
    if(berries && i==3)snprintf(line,sizeof line,"%s +12",W(W_MASS));
    else if(a.food && (a.joy||a.energy))snprintf(line,sizeof line,"%s +%d",a.joy?W(W_FUN):W(W_POWER_FOOD),a.joy?a.joy:a.energy);
    if(*line)v.label(x,y+122,144,16,line,0x02ee);
  }
  v.button(berries?prev:next,berries?"<":">",gold,24);
  v.button(close,gLang==LANG_PL?"Wróć":T(S_BACK),mint,18);
}
}
