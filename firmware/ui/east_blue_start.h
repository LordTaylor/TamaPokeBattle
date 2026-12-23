#pragma once
#include "east_blue_ui.h"
#include "pocket_pages.h"
#include "ball_picker.h"
#include "regions.h"

namespace east {
// The launch tile is a menu item only. It never becomes a region or species ID.
constexpr int startPages = (REGION_COUNT+1+3)/4;
constexpr int launch = -1, empty = -2;
constexpr int startRow(int page, int row) {
  const int index = 4*page+row-1;
  return index < REGION_COUNT ? index : empty;
}
inline void launchTile(pocket::View &v) {
  auto r=balls::regions[0];
  v.panel(r,18,pocket::gold);
  v.label(156,r.cy(),138,22,"East Blue",pocket::ink);
  sprite(v,0,Thumb,0,249,r.cy()+19,1);
  sprite(v,chopper,Thumb,0,302,r.cy()+19,1);
  sprite(v,1,Thumb,0,355,r.cy()+19,1);
}
inline bool startTap(Voyage &s,int x,int y,uint8_t roll,uint32_t now) {
  if (pages::back.hit(x,y)) {
    if (s.mode==Pick) return false;
    s={};
  } else if (pages::left.hit(x,y)) s.select(-1);
  else if (pages::right.hit(x,y)) s.select(1);
  else if (y<396) tap(s,x,y,roll,now);
  return true;
}
}
