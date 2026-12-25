#pragma once
#include <stdint.h>

// Dirt to wipe off: up to four spots at a time, never on top of each other.
namespace training {
struct Spots {
  static constexpr int SIZE=4, APART=88, LEFT=88, RIGHT=378, TOP=122, BOTTOM=330;
  struct Spot {int16_t x=0,y=0;bool alive=false;} spot[SIZE];
  int wait=0;
  static int far(int dx,int dy) {return dx*dx+dy*dy;}
  template<class Roll> void add(Roll roll) {
    int free=-1;
    for(int i=0;i<SIZE;i++)if(!spot[i].alive)free=i;
    if(free<0)return;
    for(int tries=0;tries<20;tries++){
      const int x=LEFT+roll(RIGHT-LEFT+1),y=TOP+roll(BOTTOM-TOP+1);
      bool room=far(x-233,y-233)<=172*172;
      for(const Spot &s:spot)if(s.alive && far(x-s.x,y-s.y)<APART*APART)room=false;
      if(!room)continue;
      spot[free].x=x;spot[free].y=y;spot[free].alive=true;
      return;
    }
  }
  // The nearest spot under the finger, or -1.
  int at(int x,int y,int radius) const {
    int best=-1,close=radius*radius+1;
    for(int i=0;i<SIZE;i++)if(spot[i].alive){
      const int d=far(x-spot[i].x,y-spot[i].y);
      if(d<close){close=d;best=i;}
    }
    return best;
  }
};
}
