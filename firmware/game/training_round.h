#pragma once
#include <stdint.h>
#include <math.h>

namespace training {
enum Difficulty : uint8_t { Easy, Normal, Hard };
constexpr int startingLives=3;
constexpr int delayMs(int ms,Difficulty d){return d==Easy?ms*5/4:d==Normal?ms:ms*85/100;}
constexpr int cleanRadius(Difficulty d){return d==Easy?50:d==Normal?38:29;}
enum Mode : uint8_t { Run, Rain, Guard };
enum Phase : uint8_t { Intro, Playing, Result };
constexpr int duration=42000;
struct Round {
  Difficulty level=Normal;
  Mode mode=Run;
  Phase phase=Intro;
  uint32_t last=0, seed=1;
  int time=0, wave=0, period=0, turn=0, jump=0, lane=0, previous=0;
  int points=0, lives=startingLives, flash=0;
  bool rotten=false, scored=false, good=false, manual=false;
  float player=233, target=233, shield=0, originX=0, originY=0, axisX=1, axisY=0;
  void prepare(Mode m,float x,float y,Difficulty d=Normal) {
    *this=Round{};mode=m;level=d;originX=x;originY=y;
  }
  int roll(int n) {seed=1664525u*seed+1013904223u;return (seed>>8)%n;}
  void spawn() {
    wave=0;scored=false;
    int pace=time*650/duration;
    period=delayMs((mode==Run?2350:mode==Guard?1930:1710)-pace,level);
    previous=lane;
    lane=mode==Guard?(previous+2+roll(5))%8:roll(5);
    rotten=mode==Rain && turn>=2 && turn%4==2;
  }
  void start(uint32_t now,float x,float y) {
    last=now;seed=now;phase=Playing;
    // The direction of a right tilt is learned at Start regardless of board rotation.
    float dx=x-originX,dy=y-originY,n=sqrtf(dx*dx+dy*dy);
    if(n>0.12f){axisX=dx/n;axisY=dy/n;}
    spawn();
  }
  float fraction() const {return float(wave)/period;}
  int rockX() const {return 461-int(430*fraction());}
  int height() const {return jump?int(104*4.f*jump*(950-jump)/(950.f*950)):0;}
  float angle() const {return lane*0.78539816f;}
  int fruitX() const {return 93+70*lane;}
  void input(int x,int y,bool down) {
    if(phase!=Playing)return;
    if(mode==Run && down && !jump)jump=950;
    if(mode==Rain){manual=true;target=x<74?74:x>392?392:x;}
    if(mode==Guard && (x-233)*(x-233)+(y-229)*(y-229)>900)
      shield=atan2f(float(y-229),float(x-233));
  }
  void judge(bool ok) {
    scored=true;good=ok;flash=320;
    if(ok)points++;
    else if(turn!=0)lives--; // first obstacle is practice
  }
  void tick(uint32_t now,float ax,float ay) {
    if(phase!=Playing)return;
    uint32_t dt=now-last;last=now;
    if(dt>250)dt=100; // resume without skipping an obstacle after display sleep
    if(mode==Rain&&!manual){
      float tilt=(ax-originX)*axisX+(ay-originY)*axisY;
      target=fminf(392,fmaxf(74,233+tilt*410));
    }
    while(dt && phase==Playing){
      int d=dt>10?10:dt;dt-=d;time+=d;wave+=d;
      jump=jump>d?jump-d:0;flash=flash>d?flash-d:0;
      player+=fmaxf(-d*.65f,fminf(d*.65f,target-player));
      if(!scored){
        if(mode==Run && rockX()<=122)judge(height()>=(level==Easy?22:level==Normal?34:48));
        if(mode==Rain && fraction()>=.88f)judge((fabsf(player-fruitX())<(rotten?45:level==Easy?60:level==Normal?45:35))!=rotten);
        if(mode==Guard && fraction()>=.88f)judge(cosf(angle()-shield)>=cosf(shieldArc()));
      }
      if(wave>=period){turn++;spawn();}
      if(time>=duration||!lives)phase=Result;
    }
  }
  float shieldArc() const {return level==Easy?.99f:level==Normal?.73773f:.54f;}
  int stars() const {
    int score=level==Easy?points*5/4:points;
    return score>=18?3:score>=10?2:score>=3?1:0;
  }
};
}
