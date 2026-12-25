#pragma once
#include "training_props.h"
#include "training_round.h"

// The river seen from above, in the manner of old handheld racing games.
namespace training {
namespace boat {
constexpr int LEFT=Round::LANE_X-Round::LANE_W/2, WIDTH=Round::LANE_W*Course::LANES;
constexpr uint16_t water=rgb(58,150,214), wave=rgb(112,190,236), grass=rgb(96,184,96), bush=rgb(62,146,76);
constexpr uint16_t kerbRed=rgb(226,62,58), wood=rgb(176,104,52), deck=rgb(226,170,100);

inline void rock(View v,int x,int y) {
  v.oval(x,y+15,27,8,wave);
  stone(v,x,y);
}
// The bow points up; the companion sits in the middle.
inline void hull(View v,int x,int y,int scale=1) {
  for(int i=-30;i<=26;i++){
    const int half=i<-6?int(17*sqrtf(1-(i+6)*(i+6)/576.f)):i>18?17-(i-18)/2:17;
    if(half<1)continue;
    for(int s=0;s<scale;s++){
      const int row=y+i*scale+s;
      v.span(x-half*scale,row,2*half*scale+1,ink);
      if(half>3)v.span(x-(half-2)*scale,row,2*(half-2)*scale+1,wood);
      if(half>7 && i>-20 && i<22)v.span(x-(half-6)*scale,row,2*(half-6)*scale+1,deck);
    }
  }
}
template<class Actor> void paint(View v,const Round &r,Actor actor) {
  const int flow=int(r.travelled);
  for(int y=0;y<466;y++){
    const int worldY=y-flow%88+88;  // fixed to the water, so the banks and waves slide down
    const bool red=worldY/22%2;
    v.span(0,y,LEFT-12,worldY/44%2?grass:rgb(108,196,106));
    v.span(LEFT-12,y,12,red?kerbRed:cream);
    v.span(LEFT,y,WIDTH,water);
    v.span(LEFT+WIDTH,y,12,red?kerbRed:cream);
    v.span(LEFT+WIDTH+12,y,466,worldY/44%2?grass:rgb(108,196,106));
  }
  for(int i=0;i<9;i++){
    const int y=(i*61+flow)%549-40, side=i%2?1:-1;
    v.oval(side<0?52-i%3*12:414+i%3*12,y,19,15,bush);
    v.panel({LEFT+12+i*97%(WIDTH-50),(i*83+flow)%520-20,26,3},1,wave);
  }
  for(int l=1;l<Course::LANES;l++)for(int i=0;i<8;i++)
    v.panel({LEFT+l*Round::LANE_W-1,(i*66+flow)%528-30,2,18},0,wave);
  for(int i=0;i<r.course.count;i++){
    const Course::Item &it=r.course.items[i];
    const int y=Round::ROW_START+int(it.at);
    for(int l=0;l<Course::LANES;l++)if(it.rocks>>l&1)rock(v,Round::laneX(l),y);
  }
  const int x=int(r.player);
  if(r.flash && !r.good && r.flash/80%2)return;  // blinks after a crash
  for(int i=0;i<3;i++)v.oval(x,Round::BOAT_Y+32+i*9,14-i*3+(flow/12+i)%3,3,cream);
  hull(v,x,Round::BOAT_Y);
  actor(x,Round::BOAT_Y+17,36,0);
}
}
}
