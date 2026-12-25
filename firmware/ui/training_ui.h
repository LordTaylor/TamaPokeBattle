#pragma once
#include "training_round.h"
#include "training_props.h"
#include "ball_picker.h"
#include "boat_ui.h"

namespace training {
using namespace pocket;
constexpr Rect beginButton{125,334,216,54}, exitButton{163,393,140,46};
inline Rect levelRow(int i,int rows=3){return rows>3?Rect{73,112+69*i,320,62}:Rect{73,117+88*i,320,76};}
inline int levelHit(int x,int y,int rows=3){
  for(int i=0;i<rows;i++)if(levelRow(i,rows).hit(x,y))return i;
  return -1;
}
inline void picker(View v,const char *name,bool hearts=true,int rows=3,const char *fourth=nullptr){
  v.scene(false);
  v.panel({110,39,246,66},22,ink);
  v.label(233,58,208,19,name,gold);
  v.label(233,86,225,22,W(W_DIFFICULTY),cream);
  for(int i=0;i<rows;i++){
    auto row=levelRow(i,rows);
    int y=row.cy(),n=startingLives;
    v.panel(row,24,ink);
    v.panel({row.x+5,row.y+5,row.w-10,row.h-10},20,i==0?mint:i==1?gold:i==2?0xfbca:ice);
    const char *text=W(i==0?W_EASY:i==1?W_NORMAL:i==2?W_HARD:W_ENDLESS);
    if(i==3 && fourth)text=fourth;
    if(!hearts){v.label(233,y,280,24,text,ink);continue;}
    v.label(158,y,135,24,text,ink);
    v.panel({233,y-21,140,42},18,ink);
    for(int j=0;j<n;j++)balls::heart(v,303+(2*j-n+1)*12,y-3,19,balls::heartRed);
  }
  v.button(exitButton,gLang==LANG_PL?"Wróć":T(S_BACK),ice,18);
}
inline const char* title(int m){return W(m==Run?W_RUN_GAME:m==Rain?W_RAIN_GAME:m==Boat?W_BOAT_GAME:W_GUARD_GAME);}
template<class Actor>
void paint(View v,const Round &r,Actor actor,int best,int gain,bool record){
  const bool sailing=r.mode==Boat && r.phase==Playing;
  if(!sailing)v.scene(false,r.mode==Guard);
  char t[48];
  if(r.phase!=Playing){
    v.panel({91,46,284,50},19,ink);v.label(233,71,255,25,title(r.mode),gold);
    v.oval(226,211,85,11,0x352d);
    actor(213,211,92,0);
    if(r.mode==Rain)fruit(v,294,177,false);
    if(r.mode==Guard)egg(v,294,178);
    if(r.mode==Run || r.mode==Boat)stone(v,294,191);
    v.panel({28,230,410,97},24,ink);
    if(r.phase==Intro){
      v.label(233,254,376,22,W(r.mode==Run?W_JUMP:r.mode==Rain?W_TILT:r.mode==Boat?W_STEER:W_BLOCK),cream);
      v.label(233,292,369,18,W(r.level==Endless?W_ENDLESS_HINT:r.mode==Run?W_ROCK:r.mode==Rain?W_BAD_FRUIT:r.mode==Boat?W_AVOID_ROCKS:W_SLIDE),mint);
    }else{
      snprintf(t,sizeof t,T(S_SCORE_FMT),r.points);v.label(233,251,345,22,t,gold);
      snprintf(t,sizeof t,T(r.mode==Guard?S_DEF_GAIN_FMT:S_SPD_GAIN_FMT),gain);
      v.label(233,281,346,19,t,mint);
      snprintf(t,sizeof t,T(S_RECORD_FMT),best);
      v.label(233,309,332,17,record?T(S_NEW_RECORD):t);
      for(int i=0;i<3;i++){
        int x=191+i*42;
        v.oval(x,217,15,15,ink);
        v.label(x,217,25,23,"*",i<r.stars()?gold:track);
      }
    }
    v.button(beginButton,r.phase==Intro?"START":W(W_RETRY_GAME),gold,23);
    v.button(exitButton,gLang==LANG_PL?"Wróć":T(S_BACK),ice,18);
    return;
  }
  if(sailing)boat::paint(v,r,actor);
  else if(r.mode==Guard){
    v.oval(233,229,157,157,0x224b);
    v.oval(233,229,150,150,0x1148);
    for(int i=0;i<8;i++){
      float a=i*.78539816f;
      v.oval(233+int(145*cosf(a)),229+int(145*sinf(a)),6,6,i==r.lane?gold:track);
    }
    for(int i=-20;i<=20;i++){
      float a=r.shield+i*r.shieldArc()/20;
      v.oval(233+int(97*cosf(a)),229+int(97*sinf(a)),9,9,mint);
    }
    egg(v,257,236);actor(207,264,59,0);
    if(!r.scored){
      int rad=180-int(r.fraction()*94);
      stone(v,233+int(rad*cosf(r.angle())),229+int(rad*sinf(r.angle())));
    }
  }else{
    v.panel({0,267,466,102},0,0x874c);
    v.panel({0,337,466,32},0,0xb4cb);
    for(int i=0;i<14;i++){
      int x=i*40-(r.streams()?int(r.travelled)%40:r.mode==Run?(r.time/5)%40:0);
      v.panel({x,348,21,6},3,0xe611);
      v.oval(x+9,331,12,5,0x4ca9);
    }
    if(r.mode==Run){
      v.oval(122,323,37,8,0x452a);
      actor(122,321-r.height(),79,1);
      auto obstacle=[&](int x,bool log){
        if(log){v.panel({x-25,283,50,42},9,0x6246);v.oval(x,284,25,8,0xddeb);v.oval(x,284,15,4,0xa369);}
        else stone(v,x,303);
      };
      if(r.streams())for(int i=0;i<r.course.count;i++)obstacle(Round::RUN_START-int(r.course.items[i].at),r.course.items[i].kind);
      else obstacle(r.rockX(),r.turn%2);
    }else{
      int x=int(r.player);
      v.oval(x,325,38,8,0x452a);actor(x,321,74,r.target>x+5?1:r.target<x-5?-1:0);
      if(!r.scored){
        int fy=94+int(r.fraction()*194);
        v.oval(r.fruitX(),333,18,4,r.rotten?0x5110:gold);
        fruit(v,r.fruitX(),fy,r.rotten);
      }
    }
  }
  v.panel({127,32,212,43},16,ink);
  if(r.level==Endless)snprintf(t,sizeof t,"%d   LV %d",r.points,r.stage());
  else snprintf(t,sizeof t,"%d   /   %ds",r.points,(duration-r.time+999)/1000);
  v.label(233,54,190,20,t,gold);
  v.panel({145,375,176,35},16,ink);
  int n=startingLives;
  for(int i=0;i<n;i++)balls::heart(v,233+(2*i-n+1)*15,389,22,i<r.lives?balls::heartRed:track);
  if(r.flash && !(sailing && r.good))v.label(233,357,140,24,r.good?"+1":r.missedPractice?"!":"-1",r.mode==Guard?gold:ink);
  v.label(233,427,139,17,gLang==LANG_PL?"Wróć":T(S_BACK),cream);
}
}
