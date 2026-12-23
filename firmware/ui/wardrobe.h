#pragma once
#include "pocket_ui.h"
#include "world_text.h"

namespace wardrobe {
using pocket::Rect;
constexpr uint8_t order[] = {HAT_SLIPPER,HAT_MOUSE,HAT_CROWN,HAT_FROG,HAT_WIZARD,HAT_WOVEN};
static_assert(sizeof(order)==HAT_COUNT-1,"Every hat must be selectable");
constexpr Rect open{321,119,84,66}, removeHat{96,348,130,50}, apply{240,348,130,50};
constexpr Rect cancel{153,405,160,40}, tabs{318,86,112,44};
inline Rect tile(int i) { return {77+108*(i%3),220+61*(i/3),96,52}; }

struct Picker {
  bool active=false;
  uint8_t preview=HAT_NONE;
  bool extras=false;            // druga zakladka: dodatki
  uint8_t extra=COMP_NONE;
  uint16_t unlocked=0;          // bit na kazdy dodatek
  int8_t refused=COMP_NONE;     // dotkniety, ale jeszcze zablokowany: ekran mowi, jaki cel go daje
  void begin(uint8_t current,uint8_t currentExtra=COMP_NONE,uint16_t unlockedExtras=0) {
    preview=validHat(current);
    extra=currentExtra;
    unlocked=unlockedExtras | 1 | (1<<currentExtra);
    extras=false;
    refused=COMP_NONE;
    active=true;
  }
  void step(int dir) {
    refused=COMP_NONE;
    if (extras) {
      do extra=(uint8_t)((extra+dir+COMP_COUNT)%COMP_COUNT); while(!(unlocked & (1<<extra)));
      return;
    }
    for (int i=0;i<HAT_COUNT;i++) {
      if ((i==HAT_COUNT-1?0:order[i])!=preview) continue;
      int next=(i+dir+HAT_COUNT)%HAT_COUNT;
      preview=next==HAT_COUNT-1?0:order[next];
      return;
    }
  }
  enum Result { Ignore, Preview, Save, Cancel };
  Result tap(int x,int y) {
    if (!active) return Ignore;
    if (cancel.hit(x,y)) { active=false; return Cancel; }
    if (apply.hit(x,y)) { active=false; return Save; }
    refused=COMP_NONE;
    if (tabs.hit(x,y)) { extras=!extras; return Preview; }
    if (removeHat.hit(x,y)) { (extras?extra:preview)=0; return Preview; }
    if (extras) {
      for (int i=0;i<COMP_COUNT-1;i++) {
        if (!tile(i).hit(x,y)) continue;
        if (unlocked & (1<<(i+1))) extra=(uint8_t)(i+1);
        else refused=(int8_t)(i+1);
        return Preview;
      }
      return Ignore;
    }
    for (int i=0;i<HAT_COUNT-1;i++) {
      if (!tile(i).hit(x,y)) continue;
      preview=order[i];
      return Preview;
    }
    return Ignore;
  }
};

enum Text { Title=HAT_COUNT, Off, Done, Back };
inline const char *name(uint8_t id) {
  static const char *const labels[LANG_COUNT][HAT_COUNT+4]={
    {"Sin gorro","Pantufla","Raton","Corona","Rana","Mago","Paja","Gorros","Quitar","Listo","Volver"},
    {"No hat","Slipper","Mouse","Crown","Frog","Wizard","Straw hat","Hats","Remove","Done","Cancel"},
    {"Sans chapeau","Chausson","Souris","Couronne","Grenouille","Sorcier","Paille","Chapeaux","Retirer","Valider","Annuler"},
    {"Ohne Hut","Hausschuh","Maus","Krone","Frosch","Zauberer","Strohhut","Huete","Absetzen","Fertig","Zurueck"},
    {"Senza cappello","Ciabatta","Topo","Corona","Rana","Mago","Paglia","Cappelli","Togli","Fatto","Annulla"},
    {"Sem chapeu","Pantufa","Rato","Coroa","Sapo","Mago","Palha","Chapeus","Tirar","Pronto","Cancelar"},
    {"Bez czapki","Kapeć","Myszka","Korona","Żabka","Czarodziej","Słomkowy","Czapki","Zdejmij","Gotowe","Anuluj"}
  };
  if (id < HAT_COUNT && id) {
    for (int i=0;i<HAT_COUNT-1;i++) if (order[i]==id) return labels[gLang][i+1];
  }
  return labels[gLang][id];
}

inline void icon(pocket::View &v,Rect r,uint8_t id) {
  v.drawAccessory(id,r.cx(),r.cy()-hatArt(id).height,2);
}
inline void profileButton(pocket::View &v,uint8_t current) {
  v.panel(open,16,pocket::ink);
  icon(v,{open.x,open.y,open.w,40},current?current:(uint8_t)HAT_WOVEN);
  v.label(open.cx(),open.y+50,open.w-8,16,name(Title),pocket::gold);
}
// goal: nazwa celu, ktory odblokowuje dotkniety dodatek
inline void draw(pocket::View &v,const Picker &p,const char *goal=nullptr) {
  const uint8_t id=p.extras?p.extra:p.preview;
  char text[56];
  if(p.refused && goal) snprintf(text,sizeof text,W(W_UNLOCK_FMT),goal);
  else snprintf(text,sizeof text,"%s",p.extras?W((WorldText)(W_C_NONE+id)):name(id));
  v.scene(false);
  v.panel({103,30,260,44},22,pocket::ink);
  v.label(233,52,240,22,text,pocket::gold);
  v.button(tabs,p.extras?name(Title):W(W_EXTRAS),pocket::ice,17);
  v.oval(233,204,82,11,0x552c);
  v.panel({0,246,466,220},0,pocket::ink);
  for(int i=0;i<6;i++) {
    Rect r=tile(i);
    const uint8_t item=p.extras?(uint8_t)(i+1):order[i];
    const bool open=!p.extras || (p.unlocked & (1<<item));
    v.button(r,"",item==id?pocket::gold:open?pocket::cream:0x94f3);
    if(!p.extras) { icon(v,r,item); continue; }
    v.companion(item,r.cx()-(item==COMP_BALLOON || item==COMP_FLAG || item==COMP_STAR?8:0),r.y+9,34,{r.cx()-12,r.y+8,1,38},r.y+6);
    if(!open) v.label(r.x+r.w-14,r.y+14,20,18,"?",pocket::ink);
  }
  static_assert(HAT_COUNT-1==6 && COMP_COUNT-1==6,"Six tiles on both tabs");
  v.button(removeHat,p.extras?W(W_C_NONE):name(Off),id?pocket::ice:pocket::gold,17);
  v.button(apply,name(Done),pocket::mint,18);
  v.label(cancel.cx(),cancel.cy(),130,16,name(Back));
}
}
