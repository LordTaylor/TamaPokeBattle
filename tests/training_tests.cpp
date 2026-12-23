#include "training_ui.h"
#include <cassert>
#include <cstdio>

int main(){
  using namespace training;
  static uint16_t frame[466*466+2];
  frame[0]=frame[466*466+1]=1337;
  pocket::View v{frame+1};
  auto actor=[](int x,int y,int size,int){assert(x>0 && x<466 && y>size && y<466);};
  for(int l=0;l<LANG_COUNT;l++){gLang=(Lang)l;picker(v,W(W_RUN_GAME));}
  assert(levelHit(233,410)==-1 && levelHit(233,198)==-1);
  assert(delayMs(4200,Easy)==5250 && delayMs(4200,Normal)==4200 && delayMs(4200,Hard)==3570);
  assert(cleanRadius(Easy)>cleanRadius(Normal)&&cleanRadius(Normal)>cleanRadius(Hard));
  for(auto level:{Easy,Normal,Hard}){
    auto row=levelRow(level);
    assert(levelHit(row.cx(),row.cy())==level);
    for(int x:{row.x,row.x+row.w})for(int y:{row.y,row.y+row.h})
      assert((x-233)*(x-233)+(y-233)*(y-233)<233*233);
  for(auto mode:{Run,Rain,Guard}){
    for(int pass=0;pass<2;pass++){
      Round r;
      r.prepare(mode,0,0,level);assert(r.lives==3);
      r.input(12,10,true);assert(!r.jump&&!r.manual);
      for(int l=0;l<LANG_COUNT;l++){gLang=(Lang)l;paint(v,r,actor,0,0,false);}
      uint32_t now=0xfffffabc;
      r.start(now,0,0);
      for(int i=0;i<600 && r.phase==Playing;i++){
        if(mode==Run && pass && r.rockX()<225 && r.rockX()>140 && !r.jump)r.input(100,300,true);
        if(mode==Rain)r.input(pass!=r.rotten?r.fruitX():(r.fruitX()<230?389:74),240,true);
        if(mode==Guard){
          float a=r.angle()+(pass?0:3.14f);
          r.input(233+120*cosf(a),229+120*sinf(a),true);
        }
        now+=96;
        r.tick(now,0,0);
        if(!(i%11))paint(v,r,actor,0,0,false);
        if(r.turn==0)assert(r.lives==3);
      }
      assert(r.phase==Result);
      if(pass)assert(r.points>=(level==Easy?15:18)&&r.stars()==3&&r.lives==3);
      else assert(r.points==0&&r.lives==0&&r.turn==3);
      for(int l=0;l<LANG_COUNT;l++){gLang=(Lang)l;paint(v,r,actor,24,3,pass);}
      int score=r.points;
      r.tick(now+100,0,0);assert(r.points==score);
      printf("mode %d: %d points, %d lives\n",mode,r.points,r.lives);
    }
  }
  }
  Round r;r.prepare(Rain,0,0);r.start(0,0,-.4f);
  r.tick(180,0,-.5f);assert(r.player>300);
  r.tick(400,0,.4f);assert(r.player<220);
  r.input(390,190,true);r.tick(600,0,1);assert(r.player>300);
  assert(frame[0]==1337&&frame[466*466+1]==1337);
}
