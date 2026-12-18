#pragma once
#include "pocket_ui.h"

namespace wardrobe {
using pocket::Rect;
constexpr uint8_t order[] = {HAT_SLIPPER,HAT_MOUSE,HAT_CROWN,HAT_FROG,HAT_WIZARD,HAT_WOVEN};
static_assert(sizeof(order)==HAT_COUNT-1,"Every hat must be selectable");
constexpr Rect open{321,119,84,66}, removeHat{96,348,130,50}, apply{240,348,130,50};
constexpr Rect cancel{153,405,160,40};
inline Rect tile(int i) { return {77+108*(i%3),220+61*(i/3),96,52}; }

struct Picker {
  bool active=false;
  uint8_t preview=HAT_NONE;
  void begin(uint8_t current) { preview=validHat(current); active=true; }
  void step(int dir) {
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
    if (removeHat.hit(x,y)) { preview=HAT_NONE; return Preview; }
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
inline void draw(pocket::View &v,uint8_t id) {
  v.scene(false);
  v.panel({119,30,228,44},22,pocket::ink);
  v.label(233,52,207,22,name(id),pocket::gold);
  v.oval(233,204,82,11,0x552c);
  v.panel({0,246,466,220},0,pocket::ink);
  for(int i=0;i<HAT_COUNT-1;i++) {
    Rect r=tile(i);
    v.button(r,"",order[i]==id?pocket::gold:pocket::cream);
    icon(v,r,order[i]);
  }
  v.button(removeHat,name(Off),id?pocket::ice:pocket::gold,17);
  v.button(apply,name(Done),pocket::mint,18);
  v.label(cancel.cx(),cancel.cy(),130,16,name(Back));
}
}
