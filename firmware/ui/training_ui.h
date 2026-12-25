#pragma once
#include "training_round.h"
#include "training_props.h"
#include "ball_picker.h"
#include "boat_ui.h"

namespace training {
using namespace pocket;
constexpr Rect beginButton{125,331,216,52}, exitButton{163,397,140,44};
constexpr WideButton pauseButton{{188,415,90,38},{150,411,166,55}};  // the same place in every game
inline Rect levelRow(int i,int rows=3){return rows>3?Rect{73,112+69*i,320,62}:Rect{73,117+88*i,320,76};}
inline int levelHit(int x,int y,int rows=3){
  return nearest(x,y,rows,[=](int i){return levelRow(i,rows);});
}
inline void picker(View v,const char *name,bool hearts=true,int rows=3){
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
    if(!hearts){v.label(233,y,280,24,text,ink);continue;}
    v.label(158,y,135,24,text,ink);
    v.panel({233,y-21,140,42},18,ink);
    for(int j=0;j<n;j++)balls::heart(v,303+(2*j-n+1)*12,y-3,19,balls::heartRed);
  }
  v.button(exitButton,backText(),ice,18);
}
struct Words {WorldText name,how,hint;};
inline Words words(int m){
  static const Words all[]={
    {W_RUN_GAME,W_JUMP,W_ROCK},{W_RAIN_GAME,W_TILT,W_BAD_FRUIT},{W_GUARD_GAME,W_BLOCK,W_SLIDE},{W_BOAT_GAME,W_STEER,W_AVOID_ROCKS},
    {W_CLEAN_GAME,W_CLEAN_HOW,W_CLEAN_HINT},{W_TYPES_GAME,W_TYPES_HOW,W_TYPES_HINT},{W_SACK_GAME,W_SACK_HOW,W_SACK_HINT}};
  return all[m];
}
inline const char* title(int m){return W(words(m).name);}
// One picture for each game, about 40 px high: in the menu and on its start screen.
inline void icon(View v,int m,int x,int y){
  switch(m){
    case Run: stone(v,x,y);break;
    case Rain: fruit(v,x,y+2,false);break;
    case Guard: egg(v,x,y,62);break;
    case Boat: boat::hull(v,x,y+2);break;
    case Clean: dirt(v,x-8,y+3,18);pop(v,x+17,y-6,10,0x7dff);v.oval(x+17,y-6,4,4,cream);break;
    case Matchup: v.oval(x-15,y+7,14,14,ink);v.oval(x-15,y+7,11,11,0xf2e8);v.oval(x+15,y+7,14,14,ink);v.oval(x+15,y+7,11,11,0x3cdb);
      v.oval(x,y-8,14,14,ink);v.oval(x,y-8,11,11,0x4568);break;
    case Sack: v.panel({x-2,y-24,4,12},0,ink);punchBag(v,x,y-13,26,34);break;
  }
}
struct TypeLook {  // names and colours of the types live with the battle screens
  const char *(*name)(uint8_t)=nullptr;
  uint16_t (*color)(uint8_t)=nullptr;
  const char *text(uint8_t t) const {return name?moveName(t,name(t)):"?";}
  uint16_t fill(uint8_t t) const {  // light enough for dark text
    const uint16_t c=color?color(t):track;
    return ((c>>11)+31)/2<<11|(((c>>5)&63)+63)/2<<5|((c&31)+31)/2;
  }
};
constexpr Rect quizRow(int i) {return {83,165+63*i,300,56};}
inline int quizHit(int x,int y) {return nearest(x,y,Quiz::CHOICES,quizRow);}
inline void paintQuiz(View v,const Quiz &q,const TypeLook &look){
  v.panel({105,82,256,70},20,ink);
  v.label(233,96,236,15,W(W_TYPES_HOW),cream);
  v.panel({128,109,210,38},14,look.fill(q.enemy));
  v.label(233,128,190,24,look.text(q.enemy),ink);
  for(int i=0;i<Quiz::CHOICES;i++){
    const Rect r=quizRow(i);
    const bool right=q.showing() && i==q.correct,wrong=q.showing() && i==q.picked && !right;
    if(right)v.panel({r.x-6,r.y-5,r.w+12,r.h+12},21,ink);
    v.button(r,look.text(q.choice[i]),right?mint:wrong?0xfbca:q.showing()?0x94f3:look.fill(q.choice[i]),25);
    if(right||wrong){
      v.oval(r.x+30,r.cy(),15,15,ink);
      if(right)for(int k=-3;k<=9;k++)v.panel({r.x+27+k,r.cy()+(k<1?k+3:3-k)-1,3,5},0,mint);
      else for(int k=-6;k<=6;k++){v.panel({r.x+29+k,r.cy()+k-1,3,3},0,0xfbca);v.panel({r.x+29+k,r.cy()-k-1,3,3},0,0xfbca);}
    }
  }
  v.meter(233,359,250,q.showing()?0:larger(0,q.left),q.limit,q.left*3<q.limit?0xfbca:mint);
}
template<class Actor> void paintSack(View v,const Round &r,Actor actor){
  const int since=r.time-r.hitAt;
  const int swing=since<500?int((500-since)*.05f*sinf(since*.022f)):0;
  for(int i=0;i<42;i++)v.panel({261+swing*i/42,75+i,8,1},0,ink);
  v.oval(285,338,70,10,0x352d);
  actor(117,341,88,since<120?1:0);
  punchBag(v,265+swing,116,104,206);
  char t[12];snprintf(t,sizeof t,"%d",r.points);
  v.label(265+swing,219,96,54,t,cream);
  if(since<160)pop(v,r.hitX,r.hitY,20+since/8,gold);
}
template<class Actor>
void paint(View v,const Round &r,Actor actor,int best,int gain,bool record,TypeLook look={}){
  const bool sailing=r.mode==Boat && r.phase==Playing;
  if(!sailing)v.scene(false,r.mode==Guard);
  char t[48];
  if(r.phase!=Playing){
    v.panel({91,46,284,50},19,ink);v.label(233,71,255,25,title(r.mode),gold);
    v.oval(226,211,85,11,0x352d);
    actor(213,211,92,0);
    if(r.mode==Guard)egg(v,294,178);
    else icon(v,r.mode==Boat?Run:r.mode,294,r.mode==Run || r.mode==Boat?191:181);
    v.panel({28,230,410,97},24,ink);
    if(r.phase==Intro){
      v.label(233,254,376,22,W(words(r.mode).how),cream);
      v.label(233,292,369,18,W(r.level==Endless?W_ENDLESS_HINT:words(r.mode).hint),mint);
    }else if(r.phase==Paused){
      v.label(233,256,345,27,W(W_PAUSE),gold);
      snprintf(t,sizeof t,T(S_SCORE_FMT),r.points);v.label(233,295,345,20,t,mint);
    }else{
      snprintf(t,sizeof t,T(S_SCORE_FMT),r.points);v.label(233,251,345,22,t,gold);
      snprintf(t,sizeof t,T(r.mode==Guard?S_DEF_GAIN_FMT:r.mode==Clean?S_HYG_GAIN_FMT:r.mode==Matchup?S_ATK_GAIN_FMT:r.mode==Sack?S_STR_GAIN_FMT:S_SPD_GAIN_FMT),gain);
      v.label(233,281,346,19,t,mint);
      snprintf(t,sizeof t,T(S_RECORD_FMT),best);
      v.label(233,309,332,17,record?T(S_NEW_RECORD):t);
      for(int i=0;i<3;i++){
        int x=191+i*42;
        v.oval(x,215,19,19,ink);
        star(v,x,216,16,i<r.stars()?gold:track);
      }
    }
    v.button(beginButton,r.phase==Intro?"START":W(r.phase==Paused?W_RESUME:W_RETRY_GAME),gold,23);
    v.button(exitButton,backText(),ice,18);
    return;
  }
  if(sailing)boat::paint(v,r,actor);
  else if(r.mode==Matchup)paintQuiz(v,r.quiz,look);
  else if(r.mode==Sack)paintSack(v,r,actor);
  else if(r.mode==Clean){
    v.oval(233,338,96,13,0x352d);
    actor(233,341,170,0);
    for(const Spots::Spot &s:r.spots.spot)if(s.alive)dirt(v,s.x,s.y);
    const int since=r.time-r.hitAt;
    if(since<260){v.oval(r.hitX,r.hitY,16-since/20,16-since/20,cream);pop(v,r.hitX,r.hitY,24+since/8,ice);}
  }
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
  else if(!r.timed())snprintf(t,sizeof t,T(S_SCORE_FMT),r.points);
  else snprintf(t,sizeof t,"%d   /   %ds",r.points,(r.left()+999)/1000);
  v.label(233,54,190,20,t,gold);
  int n=r.hearts()?startingLives:0;
  if(n)v.panel({145,375,176,35},16,ink);
  for(int i=0;i<n;i++)balls::heart(v,233+(2*i-n+1)*15,389,22,i<r.lives?balls::heartRed:track);
  if(r.flash && r.mode!=Matchup && r.mode!=Sack && !(sailing && r.good))v.label(233,357,140,24,r.good?"+1":r.missedPractice?"!":"-1",r.mode==Guard?gold:ink);
  v.button(pauseButton,"",ice);
  pauseMark(v,pauseButton.cx(),pauseButton.cy());
  if(r.ready){
    v.oval(233,205,52,52,gold);v.oval(233,205,47,47,ink);
    snprintf(t,sizeof t,"%d",1+(r.ready-1)*3/Round::READY_MS);v.label(233,205,70,56,t,gold);
  }
}
}
