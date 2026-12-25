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
inline void egg(View v,int x,int y,int percent=100){
  auto part=[&](int dx,int dy,int w,int h,uint16_t c){v.oval(x+dx*percent/100,y+dy*percent/100,w*percent/100,h*percent/100,c);};
  part(0,0,26,34,ink);part(0,0,23,31,cream);
  part(8,-10,9,10,0x3d4c);part(-11,9,8,7,0x3d4c);
}
inline void dirt(View v,int x,int y,int r=28){
  v.oval(x,y,r,r*9/10,ink);v.oval(x,y,r-3,r*9/10-3,0x9b48);
  v.oval(x-r/3,y-r/4,r/5,r/6,0x6246);v.oval(x+r/3,y+r/6,r/4,r/5,0x6246);
  v.oval(x-r/6,y+r/2,r/6,r/8,0x6246);
}
inline void punchBag(View v,int x,int top,int w,int h){
  v.panel({x-w/2-3,top-3,w+6,h+6},w/3+2,ink);
  v.panel({x-w/2,top,w,h},w/3,0xda8a);
  v.panel({x-w/2,top+h/5,w,h/12+1},0,0x9966);
  v.panel({x-w/2,top+h*4/5,w,h/12+1},0,0x9966);
}
inline void star(View v,int cx,int cy,int r,uint16_t color){
  for(int y=-r;y<=r;y++)for(int x=-r;x<=r;x++){
    const float turn=atan2f(float(x),float(-y))/1.2566371f, a=fabsf(turn-roundf(turn))*1.2566371f, d=sqrtf(float(x*x+y*y));
    // One edge runs from a tip at r to an inner corner at 0.45 r, 36 degrees further.
    if(d*(sinf(a)*(1-.45f*.809f)+cosf(a)*.45f*.5878f)<=r*.45f*.5878f)v.span(cx+x,cy+y,1,color);
  }
}
// Small dots around a hit.
inline void pop(View v,int x,int y,int r,uint16_t color){
  for(int i=0;i<8;i++){
    const int dx[]={10,7,0,-7,-10,-7,0,7};
    v.oval(x+dx[i]*r/10,y+dx[(i+6)%8]*r/10,5,5,color);
  }
}
inline void pauseMark(View v,int x,int y){
  v.panel({x-11,y-10,8,20},2,ink);v.panel({x+3,y-10,8,20},2,ink);
}
}
