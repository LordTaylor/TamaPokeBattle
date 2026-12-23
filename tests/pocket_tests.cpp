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
      assert(picked==(hits && !escape.hit(x,y) && !menu.hit(x,y)));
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
    assert(boxIndex(r.x+r.w,r.cy())==-1);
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
  for(Rect r:{pages::catchNow,pages::leave,pages::closeResult,pages::left,pages::right,pages::back,pages::details,pages::help,pages::save,
              pages::region,pages::filter,pages::bag,pages::claim}) bounds(r);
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
  assert(pages::hit(0,100,30,pages::key)==-1);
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

int main() {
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
