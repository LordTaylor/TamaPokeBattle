#include <initializer_list>
#include <cassert>
#include <cstdio>
#include <cstring>
#include "east_blue_start.h"
#include "pocket_pages.h"

static uint16_t screen[466*466+2];
static void render(east::Voyage &s,uint32_t now,const char *prefix=nullptr,int i=0) {
  screen[0]=screen[466*466+1]=12345;
  pocket::View v{screen+1};
  east::draw(v,s,now);
  pages::nav(v,s.mode==east::Pick,s.mode==east::Pick);
  assert(screen[0]==12345 && screen[466*466+1]==12345);
  if (!prefix) return;
  char path[512];
  snprintf(path,sizeof path,"%s%d.raw",prefix,i);
  FILE *fp=fopen(path,"wb");
  assert(fp);
  assert(fwrite(screen+1,2,466*466,fp)==466*466);
  fclose(fp);
}
int main(int argc,char **argv) {
  using namespace east; gLang=LANG_PL;
  static_assert(DEX_COUNT==984);
  static_assert(startPages==3 && startRow(0,0)==0 && startRow(2,1)==9 && startRow(2,2)==launch);
  int regionsSeen=0;
  for (int page=0;page<startPages;page++) for (int row=0;row<4;row++) {
    int region=startRow(page,row);
    if (page==2 && row==2) continue;
    if (regionsSeen==REGION_COUNT) assert(region==east::empty);
    else assert(region==regionsSeen++);
  }
  assert(regionsSeen==REGION_COUNT);
  Voyage direct;
  auto press=[&](pocket::Rect r) { return startTap(direct,r.cx(),r.cy()); };
  assert(press(pages::left)==0 && direct.hero==chopper);
  assert(press(pages::right)==0 && direct.hero==0);
  for(int i=0;i<count;i++) {
    assert(press(portrait(i))==0 && direct.hero==i);
    assert(press(go)==EAST_FIRST+i && direct.mode==Pick);
    assert(press(pages::back)==backToRegions);
  }
  pocket::View v{screen+1};
  v.scene(false);
  launchTile(v,2);
  auto tile=balls::regions[2];
  assert(v.fb[(tile.y+3)*466+tile.cx()]==pocket::gold);
  if (argc>1) {
    char path[512];
    snprintf(path,sizeof path,"%stile.raw",argv[1]);
    FILE *fp=fopen(path,"wb");
    assert(fp && fwrite(screen+1,2,466*466,fp)==466*466);
    fclose(fp);
  }
  assert(!memcmp(assets,"EB01",4));
  const uint8_t *end=assets+4+16*forms;
  for (int id=0;id<forms;id++) {
    for (auto pose:{Thumb,Idle,Walk,Attack}) {
      auto a=clip(id,pose);
      assert(a==end && a[0] && a[1]);
      if (pose==Walk || pose==Attack) assert(a[0]>=4);
      end=a+2+2*a[1];
      unsigned duration=0;
      for (int frame=0;frame<a[0];frame++) {
        int size=end[0]*end[1];
        assert(size && end[2]<end[0] && word(end+3));
        duration+=word(end+3);
        end+=5;
        assert(end+size<=assets+sizeof assets);
        for (int j=0;j<size;j++) assert(*end++<a[1]);
      }
      if (pose==Attack) assert(duration<=900);
    }
    if (id>=count) continue;
    Voyage s;
    auto r=portrait(id);
    tap(s,r.cx(),r.cy(),0,0);
    assert(s.hero==id);
    s.select(1); s.select(-1);
    assert(s.hero==id);
    render(s,0,argc>1?argv[1]:nullptr,id);
    tap(s,go.cx(),go.cy(),0,0);
    int seen=1<<id;
    for (int n=0;n<count-1;n++) {
      assert(s.mode==east::Fight && s.stage==n && !(seen&(1<<s.rival())));
      seen|=1<<s.rival();
      for (int k=0;k<4;k++) {
        auto check=s;
        if (id==chopper && k==3) {
          check.play(BATTLE_REST,50,0);
          assert(!check.animating);
          check.battle.playerHp/=2;
        }
        auto button=east::moves[k];
        tap(check,button.cx(),button.cy(),55,0xfffffff0);
        auto &t=check.turn;
        if (id==chopper && k==3) assert(t.playerHeal>check.battle.playerMaxHp/10);
        if (k<2) assert(t.playerMoveType==battleTypeMove(crew[s.form()].stats,k));
        assert(check.animating);
        auto round=check.battle.round;
        check.play(BATTLE_DODGE,42,45);
        assert(round==check.battle.round);
        render(check,883);
        assert(check.animating);
        render(check,884);
        assert(!check.animating);
      }
      if (id==chopper) {
        const int expected[]={6,7,7,8,8,9};
        assert(s.form()==expected[n]);
        assert(s.battle.player.atk==crew[s.form()].stats.atk);
      }
      if ((n==0 || id==chopper) && argc>1) {
        auto preview=s;
        preview.play(BATTLE_ATTACK_TYPE_A,88,0);
        for (int j=0;j<10;j++) render(preview,100*j,argv[1],10+10*id+10*n+j);
      }
      bool won=false;
      for (int attempt=0;attempt<8 && !won;attempt++) {
        for (int step=0;step<80 && s.mode==east::Fight;step++) {
          const auto &e=s.battle.enemy;
          auto eff=[&](int k){return battleTypeEffectPct(battleTypeMove(crew[s.form()].stats,k),e.type1,e.type2);};
          s.play(eff(0)>=eff(1)?BATTLE_ATTACK_TYPE_A:BATTLE_ATTACK_TYPE_B,(attempt*31+step*17)%100,0);
          s.tick(900);
        }
        assert(s.mode==Result);
        won=s.turn.playerWon;
        assert(s.evolving()==(id==chopper && won && n%2==0));
        if (s.evolving()) render(s,1100,argc>1?argv[1]:nullptr,130+n);
        // Resting on the roster keeps the stop; another hero starts from the beginning.
        auto rested=s, other=s;
        const bool last=s.complete();
        rested.pause(); other.pause();
        assert(rested.mode==Pick && rested.waiting()==!last);
        render(rested,0,argc>1 && n==1 && won?argv[1]:nullptr,160+id);
        other.select(1);
        assert(!other.waiting());
        other.advance();
        assert(other.stage==0 && other.retries==0);
        s.advance();
        rested.advance();
        if (last) assert(rested.stage==0);
        else assert(rested.mode==east::Fight && rested.stage==s.stage && rested.retries==s.retries &&
                    rested.battle.enemy.level==s.battle.enemy.level && !rested.waiting());
        if (!won) assert(s.stage==n && s.mode==east::Fight);
      }
      if (!won) fprintf(stderr,"Unwinnable %d vs %d\n",id,s.rival());
      assert(won);
    }
    assert(seen==(1<<count)-1 && s.mode==Pick);
  }
  assert(end==assets+sizeof assets);
  puts("East Blue: 7 routes, 42 matchups, 40 clips OK");
}
