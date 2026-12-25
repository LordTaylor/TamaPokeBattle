#pragma once
#include <stdint.h>
#include <math.h>
#include "obstacle_course.h"

namespace training {
enum Difficulty : uint8_t { Easy, Normal, Hard, Endless };  // Endless only for Run and Boat
constexpr int startingLives=3;
constexpr int delayMs(int ms,Difficulty d){return d==Easy?ms*5/4:d==Normal?ms:ms*85/100;}
constexpr int cleanRadius(Difficulty d){return d==Easy?50:d==Normal?38:29;}
enum Mode : uint8_t { Run, Rain, Guard, Boat };
constexpr bool hasEndless(Mode m){return m==Run||m==Boat;}
enum Phase : uint8_t { Intro, Playing, Result };
constexpr int duration=42000;
struct Round {
  Difficulty level=Normal;
  Mode mode=Run;
  Phase phase=Intro;
  uint32_t last=0, seed=1;
  int time=0, wave=0, period=0, turn=0, jump=0, lane=0, previous=0;
  int points=0, lives=startingLives, flash=0;
  bool rotten=false, scored=false, good=false, manual=false, missedPractice=false;
  float player=233, target=233, shield=0, originX=0, originY=0, axisX=1, axisY=0;
  // Boat rounds and every Endless round: many obstacles at once instead of one per turn.
  static constexpr int RUN_START=490, RUNNER_X=122;   // where run obstacles appear and are judged
  static constexpr int LANE_X=125, LANE_W=54;         // centre of the left lane
  static constexpr int ROW_START=30, BOAT_Y=322;      // rows of rocks travel down to the boat
  static constexpr int TOUCH_X=33, TOUCH_Y=36;        // closer than this is a crash
  Course course;
  int hitPack=-1;
  float travelled=0;
  bool streams() const {return mode==Boat||level==Endless;}
  // 0 at the start, then rises for as long as the round lasts without ever reaching 1.
  float strain() const {return time/(time+60000.f);}
  int stage() const {return 1+time/10000;}
  static int laneX(int l) {return LANE_X+LANE_W*l;}
  float speed() const {  // pixels per millisecond
    if(level==Endless)return mode==Run?.19f+.25f*strain():.15f+.25f*strain();
    return (level==Easy?.14f:level==Normal?.17f:.21f)*(1+.3f*time/duration);
  }
  void prepare(Mode m,float x,float y,Difficulty d=Normal) {
    *this=Round{};mode=m;level=d;originX=x;originY=y;
    if(mode==Boat)lane=Course::LANES/2;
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
    if(streams())course.start(now);else spawn();
  }
  float fraction() const {return float(wave)/period;}
  int rockX() const {return 461-int(430*fraction());}
  int height() const {return jump?int(104*4.f*jump*(950-jump)/(950.f*950)):0;}
  float angle() const {return lane*0.78539816f;}
  int fruitX() const {return 93+70*lane;}
  void input(int x,int y,bool down) {
    if(phase!=Playing)return;
    if(mode==Run && down && !jump)jump=950;
    if(mode==Boat && down){
      if(x<233){if(lane>0)lane--;}
      else if(lane<Course::LANES-1)lane++;
      target=laneX(lane);
    }
    if(mode==Rain){manual=true;target=x<74?74:x>392?392:x;}
    if(mode==Guard && (x-233)*(x-233)+(y-229)*(y-229)>900)
      shield=atan2f(float(y-229),float(x-233));
  }
  void judge(bool ok) {
    scored=true;good=ok;flash=320;
    if(ok)points++;
    else if(turn!=0)lives--; // first obstacle is practice
    missedPractice=!ok && turn==0;
  }
  void addObstacle() {
    if(mode==Boat){
      const float hard=level==Endless?strain():level==Easy?0:level==Normal?.3f:.55f;
      const int rocks=1+(course.roll(100)<int(40+hard*70))+(course.roll(100)<int(hard*110))+(course.roll(100)<int(hard*55-15));
      course.addRow(rocks,speed()<.27f?2:1);
      course.gap=(level==Easy?205:level==Normal?180:level==Hard?160:200-55*strain())+course.roll(25);
    }else{
      Course::Item &it=course.add();
      it.kind=course.roll(2);
      // Close groups fit into one jump, and there is always time to land before the next one.
      if(course.group)course.group--;
      else{
        course.packs++;
        if(course.issued>4)course.group=(course.roll(100)<int(strain()*110))+(course.roll(100)<int(strain()*70-15))+(course.roll(100)<int(strain()*130-65));
      }
      it.pack=course.packs;
      if(course.group)course.gap=fmaxf(48,speed()*190);  // never drawn on top of each other
      else course.gap=speed()*(1150+course.roll(900-int(700*strain())));
    }
  }
  void stream(int d) {
    const float step=speed()*d;
    travelled+=step;
    course.move(step,mode==Run?RUN_START+40:480);
    if(course.due())addObstacle();
    for(int i=0;i<course.count;i++){
      Course::Item &it=course.items[i];
      if(it.scored)continue;
      if(mode==Run){
        if(RUN_START-it.at>RUNNER_X)continue;
        // One mistake costs one life: the rest of a group it stumbled into passes by.
        if(it.pack==hitPack){it.scored=true;continue;}
        it.touched=height()<34;
        if(it.touched)hitPack=it.pack;
      }else{
        const float away=ROW_START+it.at-BOAT_Y;
        if(away<=-TOUCH_Y)continue;
        for(int l=0;l<Course::LANES;l++)
          if(it.rocks>>l&1 && fabsf(player-laneX(l))<TOUCH_X)it.touched=true;
        if(!it.touched && away<TOUCH_Y)continue;
      }
      it.scored=true;
      turn=it.practice?0:1;
      judge(!it.touched);
    }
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
      if(streams())stream(d);
      else if(!scored){
        if(mode==Run && rockX()<=122)judge(height()>=(level==Easy?22:level==Normal?34:48));
        if(mode==Rain && fraction()>=.88f)judge((fabsf(player-fruitX())<(rotten?45:level==Easy?60:level==Normal?45:35))!=rotten);
        if(mode==Guard && fraction()>=.88f)judge(cosf(angle()-shield)>=cosf(shieldArc()));
      }
      if(!streams() && wave>=period){turn++;spawn();}
      if((level!=Endless && time>=duration)||!lives)phase=Result;
    }
  }
  // Leaving an endless round keeps what was earned. False when there is nothing to keep.
  bool stop() {
    if(phase!=Playing || level!=Endless || !points)return false;
    phase=Result;
    return true;
  }
  float shieldArc() const {return level==Easy?.99f:level==Normal?.73773f:.54f;}
  int stars() const {
    if(streams()){
      const int all=level==Endless?60:level==Easy?22:level==Normal?31:44;
      return points>=all?3:points>=all/2?2:points>=all/6?1:0;
    }
    int score=level==Easy?points*5/4:points;
    return score>=18?3:score>=10?2:score>=3?1:0;
  }
};
}
