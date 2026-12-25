#pragma once
#include <stdint.h>

namespace training {
// A stream of obstacles that keeps coming, several on screen at once.
// Positions are pixels travelled since an obstacle appeared; the owner judges and draws them.
struct Course {
  static constexpr int LANES=5, SIZE=10;
  struct Item {
    float at=0;
    uint8_t rocks=0;       // boat: blocked lanes, one bit each
    uint8_t kind=0;        // run: which obstacle to draw
    int pack=0;            // run: obstacles that follow closely share a number
    bool practice=false, touched=false, scored=false;
  };
  Item items[SIZE];
  int count=0, issued=0, group=0, packs=0;  // group: obstacles still to follow close behind the last one
  int safe=LANES/2;        // a free lane in every row, reachable from the row before
  float gap=0;             // pixels between the last obstacle and the next
  uint32_t seed=1;

  int roll(int n) {seed=1664525u*seed+1013904223u;return int((seed>>8)%uint32_t(n));}
  void start(uint32_t s) {*this=Course{};seed=s;}
  void move(float px,int length) {
    for(int i=0;i<count;i++)items[i].at+=px;
    while(count && items[0].at>length) {
      for(int i=1;i<count;i++)items[i-1]=items[i];
      count--;
    }
  }
  bool due() const {return count<SIZE && (!count || items[count-1].at>=gap);}
  Item &add() {
    Item &it=items[count++];
    it=Item{};
    it.practice=issued++==0;
    return it;
  }
  // The free lane shifts by at most `reach`, so a way through always exists.
  void addRow(int rocks,int reach) {
    Item &it=add();
    const int next=safe-reach+roll(2*reach+1);
    safe=next<0?0:next>=LANES?LANES-1:next;
    for(int left=rocks<LANES-1?rocks:LANES-1;left;) {
      const int lane=roll(LANES);
      if(lane==safe || it.rocks>>lane&1)continue;
      it.rocks|=1<<lane;
      left--;
    }
  }
};
}
