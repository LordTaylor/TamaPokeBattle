#pragma once
#include "battle.h"
#include "dex.h"

// Which type is strong against the shown one? Three answers, exactly one of them right.
namespace training {
struct Quiz {
  static constexpr int CHOICES=3, NOTHING=-1;
  static constexpr int PRAISE_MS=450, LESSON_MS=1800;  // a mistake shows the right answer long enough to read
  uint8_t enemy=TYPE_GRASS, choice[CHOICES]={TYPE_FIRE,TYPE_WATER,TYPE_GRASS}, correct=0;
  int8_t picked=NOTHING;
  int left=0, limit=1, reveal=0;
  bool showing() const {return reveal>0;}
  template<class Roll> void ask(Roll roll,int ms) {
    static constexpr uint8_t pairs[][2]={
      {TYPE_GRASS,TYPE_FIRE},{TYPE_FIRE,TYPE_WATER},{TYPE_WATER,TYPE_GRASS},{TYPE_ELECTRIC,TYPE_GROUND},
      {TYPE_ROCK,TYPE_WATER},{TYPE_GROUND,TYPE_WATER},{TYPE_FLYING,TYPE_ELECTRIC},{TYPE_POISON,TYPE_PSYCHIC},
      {TYPE_PSYCHIC,TYPE_BUG},{TYPE_GHOST,TYPE_GHOST},{TYPE_DRAGON,TYPE_ICE},{TYPE_ICE,TYPE_FIRE}};
    static constexpr uint8_t others[]={TYPE_NORMAL,TYPE_FIRE,TYPE_WATER,TYPE_ELECTRIC,TYPE_GRASS,TYPE_ICE,TYPE_FIGHTING,
      TYPE_POISON,TYPE_GROUND,TYPE_FLYING,TYPE_PSYCHIC,TYPE_BUG,TYPE_ROCK,TYPE_GHOST,TYPE_DRAGON};
    const uint8_t before=enemy;
    int q;
    do q=roll(int(sizeof pairs/sizeof *pairs)); while(pairs[q][0]==before);
    enemy=pairs[q][0];
    correct=roll(CHOICES);
    for(auto &c:choice)c=TYPE_NONE;
    choice[correct]=pairs[q][1];
    for(int i=0;i<CHOICES;i++){
      if(i==correct)continue;
      uint8_t c;
      do c=others[roll(int(sizeof others))];
      while(c==choice[0]||c==choice[1]||c==choice[2]||battleTypeEffectPct(c,enemy,TYPE_NONE)>100);
      choice[i]=c;
    }
    picked=NOTHING;reveal=0;left=limit=ms;
  }
  bool answer(int i) {  // NOTHING when the time ran out
    picked=i;
    const bool ok=i==correct;
    reveal=ok?PRAISE_MS:LESSON_MS;
    return ok;
  }
};
}
