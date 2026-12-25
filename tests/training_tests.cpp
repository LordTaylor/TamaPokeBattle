#include "training_ui.h"
#include "pocket_pages.h"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <algorithm>

using namespace training;

// A player who plans ahead, or one who never touches the screen.
static void steer(Round &r,bool plays){
  if(!plays)return;
  if(r.mode==Run){
    for(int i=0;i<r.course.count;i++){
      auto &it=r.course.items[i];
      const float ms=(Round::RUN_START-it.at-Round::RUNNER_X)/r.speed();
      if(!it.scored && ms>60 && ms<150 && !r.jump)r.input(100,300,true);
    }
    return;
  }
  for(int i=0;i<r.course.count;i++){
    auto &it=r.course.items[i];
    if(it.scored)continue;
    // Wait until the row before is behind, then take the nearest gap that is open.
    int best=-1;
    for(int l=0;l<Course::LANES;l++)
      if(!(it.rocks>>l&1) && (best<0 || abs(l-r.lane)<abs(best-r.lane)))best=l;
    assert(best>=0);
    if(best!=r.lane)r.input(best<r.lane?100:350,300,true);
    return;
  }
}

template<class Actor> static void streams(pocket::View v,Actor actor){
  for(auto mode:{Run,Boat})for(auto level:{Easy,Normal,Hard,Endless}){
    if(mode==Run && level!=Endless)continue;
    for(uint32_t seed:{1u,77u,0xfffffff0u})for(bool plays:{false,true}){
      Round r;
      r.prepare(mode,0,0,level);
      assert(r.streams());
      for(int l=0;l<LANG_COUNT;l++){gLang=(Lang)l;paint(v,r,actor,9,0,false);}
      uint32_t now=seed;
      r.start(now,0,0);
      int busiest=0,rocks=0,early=0,rows=0;
      const float slow=r.speed();
      // Ten minutes: an endless round must stay passable.
      for(int i=0;i<15000 && r.phase==Playing;i++){
        const int before=r.course.issued;
        steer(r,plays);
        now+=40;
        r.tick(now,0,0);
        if(r.course.issued!=before){
          auto &it=r.course.items[r.course.count-1];
          if(mode==Boat){
            assert(it.rocks && it.rocks<31 && !(it.rocks>>r.course.safe&1));
            rocks+=__builtin_popcount(it.rocks);rows++;
            if(r.time<20000)early=rocks*100/rows;
          }
        }
        busiest=std::max(busiest,r.course.count);
        assert(r.course.count<=Course::SIZE && r.points<=r.course.issued);
        if(!(i%37))paint(v,r,actor,0,0,false);
        if(r.points==0 && !plays && r.course.issued==1)assert(r.lives==3);  // practice costs nothing
      }
      printf("%s level %d %s: %d points, %d lives, %ds, stage %d, %d on screen\n",mode==Run?"run":"boat",level,
             plays?"plays":"idles",r.points,r.lives,r.time/1000,r.stage(),busiest);
      if(!plays){assert(r.phase==Result && r.lives==0 && r.time<60000);continue;}
      if(level==Endless){
        assert(r.phase==Playing || (mode==Boat && r.time>60000));  // no time limit, and fair for a good player
        assert(r.speed()>slow*1.3f && r.stage()>=7 && busiest>=(mode==Run?2:3));
        if(mode==Boat)assert(rocks*100/rows>early);
      }else assert(r.phase==Result && r.time>=duration && r.lives>0 && r.stars()==3);
      for(int l=0;l<LANG_COUNT;l++){gLang=(Lang)l;paint(v,r,actor,24,3,true);}
    }
  }
  for(int i=0;i<4;i++){
    auto row=levelRow(i,4);
    assert(levelHit(row.cx(),row.cy(),4)==i && !row.hit(exitButton.cx(),exitButton.y));
    for(int x:{row.x+8,row.x+row.w-9})for(int y:{row.y+4,row.y+row.h-5})
      assert((x-233)*(x-233)+(y-233)*(y-233)<233*233);
  }
  for(int l=0;l<LANG_COUNT;l++){gLang=(Lang)l;picker(v,W(W_BOAT_GAME),true,4);}
  Round r;
  r.prepare(Guard,0,0);assert(r.lane==0);  // where its first attack has always come from
  // Stumbling into a group costs one life, whatever its length.
  int longest=0;
  for(uint32_t seed=1;seed<40;seed++){
    r.prepare(Run,0,0,Endless);r.start(seed,0,0);
    r.time=240000;r.course.issued=9;r.course.packs=1;
    uint32_t now=seed;
    int lastHit=-1,biggest=0;
    while(r.phase==Playing){
      const int lives=r.lives;
      now+=10;r.tick(now,0,0);
      if(r.lives<lives){assert(r.hitPack!=lastHit);lastHit=r.hitPack;}
      int same=0;
      for(int i=0;i<r.course.count;i++){
        same+=r.course.items[i].pack==r.course.items[0].pack;
        if(i)assert(r.course.items[i].at<=r.course.items[i-1].at-48);
      }
      biggest=std::max(biggest,same);
    }
    longest=std::max(longest,biggest);
  }
  assert(longest==4);
  // Leaving an endless round keeps its points, a timed or empty one just ends.
  r.prepare(Run,0,0,Endless);r.start(1,0,0);
  assert(!r.stop() && r.phase==Playing);
  r.points=7;assert(r.stop() && r.phase==Result && !r.stop());
  r.prepare(Run,0,0,Hard);r.start(1,0,0);r.points=7;assert(!r.stop());
  r.prepare(Boat,0,0);r.start(5,0,0);
  for(int i=0;i<9;i++)r.input(50,300,true);
  assert(r.lane==0);
  r.input(400,300,false);assert(r.lane==0);  // only a new touch steers
  for(int i=0;i<9;i++)r.input(400,300,true);
  assert(r.lane==Course::LANES-1);
}

static const char *typeName(uint8_t){return "TYPE";}
static uint16_t typeColor(uint8_t){return 0x4C98;}

template<class Actor> static void touchGames(pocket::View v,Actor actor){
  const TypeLook look{typeName,typeColor};
  auto show=[&](const Round &r){for(int l=0;l<LANG_COUNT;l++){gLang=(Lang)l;paint(v,r,actor,12,3,r.points>4,look);}};
  for(auto level:{Easy,Normal,Hard})for(uint32_t seed=1;seed<30;seed++)for(int style=0;style<3;style++){  // 0 plays, 1 misses, 2 idles
    Round r;
    r.prepare(Clean,0,0,level);
    if(seed==1)show(r);
    uint32_t now=seed;
    r.start(now,0,0);
    assert(r.spots.spot[0].alive||r.spots.spot[1].alive||r.spots.spot[2].alive||r.spots.spot[3].alive);
    while(r.phase==Playing){
      for(const auto &a:r.spots.spot)if(a.alive){
        assert(Spots::far(a.x-233,a.y-233)<=172*172 && !pauseButton.hit(a.x,a.y));
        for(const auto &b:r.spots.spot)if(&a!=&b && b.alive)assert(Spots::far(a.x-b.x,a.y-b.y)>=Spots::APART*Spots::APART);
      }
      now+=40;
      r.tick(now,0,0);
      if(r.phase!=Playing)break;
      if(style==0 && r.time%400<40)for(auto &s:r.spots.spot)if(s.alive){
        const int x=s.x+cleanRadius(level)-1,y=s.y,points=r.points;
        r.input(x,y,true);
        assert(r.points==points+1);
        r.input(x,y,true);  // a double tap costs nothing, it may only reach the next spot
        assert(r.lives==3);
        break;
      }
      if(style==1 && r.time%400<40)r.input(233,20,true);
      if(seed==1 && r.time%1000<40)show(r);
    }
    assert(r.left()==0||r.lives==0);
    if(style==0)assert(r.lives==3 && r.stars()==3);
    if(style==1)assert(r.lives==0 && r.points==0 && r.time<2500);
    if(style==2)assert(r.lives==3 && r.points==0 && r.stars()==0);
    if(seed==1)show(r);
  }
  for(auto level:{Easy,Normal,Hard})for(uint32_t seed=1;seed<60;seed++){
    Round r;
    r.prepare(Matchup,0,0,level);
    if(seed==1)show(r);
    uint32_t now=seed;
    r.start(now,0,0);
    for(int n=0;n<40;n++){
      const Quiz &q=r.quiz;
      const uint8_t enemy=q.enemy;
      for(int i=0;i<Quiz::CHOICES;i++)assert((battleTypeEffectPct(q.choice[i],q.enemy,TYPE_NONE)>100)==(i==q.correct));
      assert(q.choice[0]!=q.choice[1] && q.choice[0]!=q.choice[2] && q.choice[1]!=q.choice[2]);
      const Rect row=quizRow(q.correct);
      r.answer(quizHit(row.x+5,row.y+3));
      assert(r.points==n+1 && q.showing());
      r.answer((q.correct+1)%3);assert(r.lives==3);  // the shown answer is no new question
      if(seed==1)show(r);
      for(int t=0;t<Quiz::PRAISE_MS;t+=10)r.tick(now+=10,0,0);
      assert(!q.showing() && q.enemy!=enemy && r.phase==Playing);
    }
    assert(r.stars()==3);
    r.answer((r.quiz.correct+1)%3);assert(r.lives==2 && r.points==40);
    if(seed==1)show(r);
    int waited=0;
    while(r.phase==Playing){r.tick(now+=10,0,0);waited+=10;if(r.lives==0)assert(r.quiz.showing()||r.phase==Result);}
    assert(r.lives==0 && abs(waited-3*Quiz::LESSON_MS-2*quizMs(level))<100);  // even the last mistake is explained
    if(seed==1)show(r);
  }
  assert(quizHit(quizRow(2).cx(),pauseButton.cy())==-1);
  Round r;
  r.prepare(Sack,0,0,Normal);show(r);
  uint32_t now=9;
  r.start(now,0,0);
  for(int i=0;i<1000 && r.phase==Playing;i++){r.tick(now+=20,0,0);if(i%8==0)r.input(200,200,true);if(i%50==0)show(r);r.input(200,200,false);}
  assert(r.phase==Result && r.time>=10000 && r.points>60 && r.points<65 && r.lives==3 && r.stars()==3);
  show(r);
  // A break freezes every game and gives time to get ready again.
  for(auto mode:{Run,Rain,Guard,Boat,Clean,Matchup,Sack}){
    r.prepare(mode,0,0,Normal);r.pause();assert(r.phase==Intro);
    r.start(now=5,0,0);r.tick(now+=200,0,0);
    r.pause();assert(r.phase==Paused);
    const int time=r.time,left=r.quiz.left;
    show(r);
    r.tick(now+=60000,0,0);r.input(200,200,true);r.answer(0);
    assert(r.time==time && r.quiz.left==left && r.points==0 && r.lives==3 && !r.stop());
    r.resume(now);assert(r.phase==Playing && r.ready);
    show(r);
    r.input(200,200,true);r.answer(0);assert(r.points==0 && r.lives==3 && !r.jump);
    for(int t=0;t<Round::READY_MS;t+=100)r.tick(now+=100,0,0);
    assert(!r.ready && r.time==time);
    r.tick(now+=20,0,0);assert(r.time==time+20);
  }
  r.prepare(Run,0,0,Endless);r.start(1,0,0);r.points=3;r.pause();assert(r.stop() && r.phase==Result);
}

int main(){
  static uint16_t frame[466*466+2];
  frame[0]=frame[466*466+1]=1337;
  pocket::View v{frame+1};
  auto actor=[](int x,int y,int size,int){assert(x>0 && x<466 && y>size && y<466);};
  for(int l=0;l<LANG_COUNT;l++){gLang=(Lang)l;picker(v,W(W_RUN_GAME));}
  assert(levelHit(233,410)==-1 && levelHit(233,198)==0);
  assert(delayMs(4200,Easy)==5250 && delayMs(4200,Normal)==4200 && delayMs(4200,Hard)==3570);
  assert(quizMs(Easy)>quizMs(Normal)&&quizMs(Normal)>quizMs(Hard));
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
  streams(v,actor);
  touchGames(v,actor);
  for(int l=0;l<LANG_COUNT;l++){
    gLang=(Lang)l;
    const char *names[6];
    for(int i=0;i<6;i++)names[i]=title(i);
    pages::games(v,names,[&](int i,int x,int y){icon(v,i,x,y);});
    for(int id=W_CLEAN_GAME;id<=W_RESUME;id++){
      int width=0;
      for(const char *p=W((WorldText)id);*p;){
        const Glyph &g=nextGlyph(p);
        assert(g.code!='?' || strchr(W((WorldText)id),'?'));
        width+=g.width;
      }
      assert(width*16/24<=369);  // readable without shrinking much
    }
  }
  Round r;r.prepare(Rain,0,0);r.start(0,0,-.4f);
  r.tick(180,0,-.5f);assert(r.player>300);
  r.tick(400,0,.4f);assert(r.player<220);
  r.input(390,190,true);r.tick(600,0,1);assert(r.player>300);
  assert(frame[0]==1337&&frame[466*466+1]==1337);
}
