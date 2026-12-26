#include "touch_input.h"
#include "pocket_ui.h"
#include "snack_menu.h"
#include "wardrobe.h"
#include "ball_picker.h"
#include "pocket_pages.h"
#include "catch_screen.h"
#include <cassert>
#include <cstdio>

using namespace pocket;

static void bounds(Rect r) {
  assert(r.hit(r.cx(), r.cy()));
  assert(!r.hit(r.x+r.w, r.cy()) && !r.hit(r.cx(), r.y+r.h));
  // A 12 px corner inset accounts for rounded buttons.
  for (int x : {r.x+12,r.x+r.w-13})
    for (int y : {r.y+6,r.y+r.h-7})
      assert((x-233)*(x-233)+(y-233)*(y-233) < 233*233);
}

static void testTouch() {
  BattleStats water = {};
  water.type1=TYPE_WATER;
  for (Rect r: home) bounds(r);
  assert(home[Box].hit(354,350) && homeCard(Box)==11);
  assert(homeCard(Team)==10 && homeCard(Profile)==0);
  for (Rect r: {keep,collect,menu,escape,dodge,rest}) bounds(r);
  for (bool plain : {false,true}) {
    Move row[3];
    int n=moves(water,plain,row);
    for (int i=0;i<n;++i) bounds(row[i].rect);
    for (int y=0;y<466;++y) for (int x=0;x<466;++x) {
      int hits=0;
      for (Rect r: home) hits+=r.hit(x,y);
      assert(hits<=1);
      assert(!(collect.hit(x,y) && keep.hit(x,y)));
      hits=menu.hit(x,y)+escape.hit(x,y)+rest.hit(x,y)+dodge.hit(x,y);
      for (int i=0;i<n;++i) hits+=row[i].rect.hit(x,y);
      assert(hits<=1);
      BattleAction action=BATTLE_ATTACK;
      bool picked=actionAt(water,plain,x,y,action);
      int away=9999;
      for (Rect r: {rest,dodge}) away=smaller(away,r.away(x,y));
      for (int i=0;i<n;++i) {
        away=smaller(away,row[i].rect.away(x,y));
        if (row[i].rect.hit(x,y)) assert(action==row[i].action);
      }
      assert(picked==(away<=SLACK*SLACK));  // a near miss still counts
    }
  }
  BattleAction a=BATTLE_ATTACK;
  assert(actionAt(water,false,140,310,a) && battleMoveType(water,a)==TYPE_WATER);
  assert(actionAt(water,false,326,310,a) && battleMoveType(water,a)==TYPE_ICE);
  assert(actionAt(water,true,107,310,a) && a==BATTLE_ATTACK_QUICK);
  assert(actionAt(water,true,233,310,a) && a==BATTLE_ATTACK);
  assert(actionAt(water,true,359,310,a) && a==BATTLE_ATTACK_HEAVY);
  assert(actionAt(water,false,150,380,a) && a==BATTLE_DODGE);
  assert(actionAt(water,false,300,380,a) && a==BATTLE_REST);
  for (int i=1;i<=DEX_COUNT;++i) {
    auto mine=wildBattleStats(i,2);
    for (int x : {140,326}) {
      assert(actionAt(mine,false,x,310,a));
      assert(battleMoveType(mine,a)!=TYPE_NONE);
    }
  }
}

static uint16_t pixels[466*466+2];
static void testPaint() {
  pixels[0]=pixels[466*466+1]=12345;
  View view{pixels+1};
  const int values[]={0,25,75,100};
  auto battle=beginBattleRuntime(wildBattleStats(387,2),wildBattleStats(37,3));
  assert(battleTypeEffectPct(TYPE_WATER,TYPE_FIRE,0)==120);
  assert(battleTypeEffectPct(TYPE_ICE,TYPE_FIRE,0)==85);
  for (int l=0;l<LANG_COUNT;l++) {
    gLang=(Lang)l;
    view.scene(false,l%2);
    view.homeControls("*FROAKIE",100,values,l%2);
    view.evolveButton();
    assert(view.fb[evolve.cy()*466+evolve.x+6]==evoRed);
    view.scene(true);
    view.fighter(133,"FROAKIE",100,0,100,"WATER",false);
    view.fighter(333,"VULPIX",1,100,100,"FIRE",true);
    view.battleControls(battle,false,"WATER","ICE","",0);
    assert(view.fb[300*466+70]==mint && view.fb[300*466+260]==ice);
    view.battleControls(battle,true,"WATER","ICE","HIT",123);
    view.caughtControls("VULPIX",0);
    assert(view.fb[320*466+115]!=gold);
    view.caughtControls("VULPIX",5);
    assert(view.fb[320*466+115]==gold);
  }
  assert(pixels[0]==12345 && pixels[466*466+1]==12345);
}
static void testWardrobe() {
  wardrobe::Picker picker;
  View view{pixels+1};
  bool seen[HAT_COUNT]={};
  for (int i=0;i<HAT_COUNT-1;++i) {
    uint8_t id=wardrobe::order[i];
    assert(id && id<HAT_COUNT && !seen[id]);
    seen[id]=true;
    auto r=wardrobe::tile(i);
    bounds(r);
    picker.begin(HAT_NONE);
    assert(picker.tap(r.cx(),r.cy())==wardrobe::Picker::Preview);
    assert(picker.preview==id && picker.active);
    wardrobe::draw(view,picker);
    assert(picker.tap(307,366)==wardrobe::Picker::Save && !picker.active);
    assert(picker.preview==id);
    picker.begin(id);
    picker.step(1);
    picker.step(-1);
    assert(picker.preview==id);
    assert(picker.tap(162,370)==wardrobe::Picker::Preview && !picker.preview);
    assert(picker.tap(233,425)==wardrobe::Picker::Cancel && !picker.active);
    auto &art=hatArt(id);
    for(int y=0;y<art.height;y++){
      assert(strlen(art.rows[y])==HAT_W);
      for(int x=0;x<HAT_W;x++) assert(art.rows[y][x]=='.'||hatPixelColor(art.rows[y][x]));
    }
  }
  assert(wardrobe::order[0]==HAT_SLIPPER);
  CatchRing ring;
  assert(ring.begin(66,0,0));
  for (uint32_t t=0;t<=4000;t+=25) catchui::draw(view,ring,t,"MACHOP");
  assert(pixels[0]==12345 && pixels[466*466+1]==12345);
}

static void testBallPicker() {
  using namespace balls;
  for(Rect r:regions) bounds(r);
  for(Rect r:{accept,cancel,sortBox,filterBox,favorite,prev,next}) bounds(r);
  for(bool starter:{true,false}) {
    for(int i=0;i<(starter?3:6);++i) {
      Rect r=orb(i,starter);
      bounds(r);
      for(int y=r.y;y<r.y+r.h;y++) for(int x=r.x;x<r.x+r.w;x++) {
        assert(pick(x,y,starter)==i);
        assert(!accept.hit(x,y) && !cancel.hit(x,y));
      }
    }
    assert(pick(accept.cx(),accept.cy(),starter)==-1);
    assert(pick(cancel.cx(),cancel.cy(),starter)==-1);
  }
  for(int i=0;i<5;i++) {
    Rect r=tile(i);
    bounds(r);
    assert(boxIndex(r.cx(),r.cy())==i);
    assert(boxIndex(r.x+r.w,r.cy())==i);  // the gap belongs to the nearest ball
  }
  for(Rect r:{prev,next,sortBox,filterBox}) assert(boxIndex(r.cx(),r.cy())==-1);
  static uint16_t frame[466*466+2];
  frame[0]=frame[466*466+1]=12345;
  View v{frame+1};
  const uint8_t test[]={3,1,1,0x34,0x12,255,0,255};
  stage(v,"Kalos","Froakie",test);
  assert(frame[1+124*466+233]==0x1234);
  for(int i=0;i<6;i++) slot(v,i,false,i==0,i<5,test);
  for(int i=0;i<3;i++) slot(v,i,true,i==1,true,nullptr);
  for(int i=0;i<5;i++) entry(v,i,test,"#001 BULBASAUR","TRAWA TRUJACY",true);
  footer(v);
  for(int p:{0,1,50,100}) holdButton(v,accept,"PRZYTRZYMAJ",p);
  favoriteButton(v,true);
  assert(frame[1+(favorite.cy()-4)*466+favorite.cx()]==heartRed);
  favoriteButton(v,false);
  assert(frame[1+(favorite.cy()-4)*466+favorite.cx()]==ink);
  assert(pick(favorite.cx(),favorite.cy(),false)==-1);
  assert(frame[0]==12345 && frame[466*466+1]==12345);
}

static void testPages() {
  for(const Rect &r:std::initializer_list<Rect>{pages::catchNow,pages::leave,pages::closeResult,pages::left,pages::right,pages::back,pages::details,pages::help,pages::save,
              pages::region,pages::filter,pages::bag,pages::claim}) bounds(r);
  // The bottom bar answers everywhere, each press by exactly one of its buttons.
  for(int x=0;x<466;x++) for(int y=392;y<466;y++)
    assert(pages::left.hit(x,y)+pages::back.hit(x,y)+pages::right.hit(x,y)==1);
  for(const WideButton &b:{pages::left,pages::back,pages::right})
    for(int x:{b.x,b.x+b.w-1}) for(int y:{b.y,b.y+b.h-1}) assert(b.hit(x,y));
  assert(!pages::back.hit(233,391));
  auto grid=[](int n,Rect (*layout)(int)) {
    for(int i=0;i<n;++i) {
      Rect r=layout(i);
      bounds(r);
      for(int y=r.y;y<r.y+r.h;++y) for(int x=r.x;x<r.x+r.w;++x)
        assert(pages::hit(x,y,n,layout)==i);
      assert(r.y+r.h<398);
    }
    assert(pages::hit(233,415,n,layout)==-1);
  };
  grid(30,pages::key);
  grid(16,pages::cell);
  grid(3,pages::site);
  grid(3,pages::trip);
  grid(4,pages::food);
  grid(4,pages::item);
  grid(6,pages::game);
  grid(pages::MORE,pages::moreGame);
  assert(pages::hit(0,100,30,pages::key)==-1);
  const Rect first=pages::item(0),second=pages::item(1);
  assert(pages::hit(first.x-SLACK,first.cy(),4,pages::item)==0);
  assert(pages::hit(first.x-SLACK-1,first.cy(),4,pages::item)==-1);
  assert(pages::hit(first.x+first.w+2,first.cy(),4,pages::item)==0);
  assert(pages::hit(second.x-3,first.cy(),4,pages::item)==1);
  static uint16_t frame[466*466+2];
  frame[0]=frame[466*466+1]=12345;
  View v{frame+1};
  pages::Typography pen{frame+1};
  const char *lines[]={"Żywioły","Szybkość","Złap","Wróć","Czapki","Wybieram"};
  for(int l=0;l<LANG_COUNT;l++) {
    gLang=(Lang)l;
    pages::helpPage(v,T(S_EXPEDITION),lines,1,8);
    pages::keyboard(v,T(S_TRAINER_NAME),"TEST","ABCDEFGHIJKLMNOPQRSTUVWXYZ.-");
    for(int y=0;y<466;++y) {
      pen.setCursor(y-45,y);
      pen.setTextSize(y%6+1);
      pen.print("Szybkość 200");
    }
  }
  assert(frame[0]==12345 && frame[466*466+1]==12345);
}

static void testGestures() {
  using namespace touchin;
  assert(classify(0,0,80)==Tap && classify(30,-40,900)==Tap && classify(5,5,3000)==Tap);  // slow and rolling fingers
  assert(classify(0,0,TAP_MS)==None);
  assert(classify(-90,20,400)==Left && classify(120,-60,1000)==Right);
  assert(classify(10,-75,300)==Up && classify(-40,100,700)==Down);
  assert(classify(50,5,120)==Right && classify(3,-48,100)==Up);  // a quick flick
  assert(classify(50,5,400)==Tap && classify(50,40,120)==Tap);
  assert(classify(90,90,300)==None && classify(200,0,2000)==None);  // undecided or dragged: do nothing
  Contact c;
  assert(!c.update(true,false,5) && c.update(true,true,10));
  assert(c.update(true,false,30) && c.lifting() && c.update(true,true,40) && !c.lifting());  // one lost report
  assert(c.update(true,false,60) && c.update(false,false,80) && !c.update(false,false,60+Contact::LIFT_MS));
  assert(c.update(true,true,0xfffffff0u) && c.update(true,false,0xfffffffau) && !c.update(false,false,30));
  LiftGuard g;
  assert(!g.update(true,true,1));
  g.hold(100);
  assert(g.update(true,true,120) && g.update(false,false,200) && g.update(true,true,260));
  assert(!g.update(true,false,280) && !g.update(true,true,300));  // lifted, the next press counts
  g.hold(400);
  assert(g.update(false,false,400+LiftGuard::SILENT_MS-1) && !g.update(false,false,400+LiftGuard::SILENT_MS));
}

int main() {
  testGestures();
  for(int i=0;i<4;i++){
    auto r=snacks::tile(i);
    bounds(r);
    assert(pages::hit(r.cx(),r.cy(),4,snacks::tile)==i);
  }
  bounds(snacks::next); bounds(snacks::prev); bounds(snacks::close);
  testPages();
  testBallPicker();
  testTouch();
  testPaint();
  testWardrobe();
  puts("Pocket: touch, types, seven languages and framebuffer OK");
}
