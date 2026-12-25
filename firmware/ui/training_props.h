#pragma once
#include "pocket_ui.h"

namespace training {
using namespace pocket;
inline void fruit(View v,int x,int y,bool bad){
  v.oval(x,y,21,21,ink);
  v.oval(x,y,18,18,bad?0x5110:0xf169);
  v.oval(x+7,y-18,10,5,bad?track:0x26ec);
  if(bad){
    for(int i=-9;i<=9;i++){v.span(x+i-2,y+i,5,cream);v.span(x-i-2,y+i,5,cream);}
  }else v.oval(x-6,y-6,5,6,cream);
}
inline void stone(View v,int x,int y){
  v.panel({x-22,y-20,44,40},13,ink);
  v.panel({x-19,y-17,38,34},11,0x836b);
  v.oval(x-6,y-8,10,5,0xe634);
  v.oval(x+9,y+7,6,5,0x5207);
}
inline void egg(View v,int x,int y){
  v.oval(x,y,26,34,ink);v.oval(x,y,23,31,cream);
  v.oval(x+8,y-10,9,10,0x3d4c);v.oval(x-11,y+9,8,7,0x3d4c);
}
}
