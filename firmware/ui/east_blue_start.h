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
  const int index = 4*page+row;
  return index < REGION_COUNT ? index : index==REGION_COUNT ? launch : empty;
}
inline void launchTile(pocket::View &v,int row) {
  auto r=balls::regions[row];
  v.panel(r,18,pocket::gold);
  v.label(156,r.cy(),138,22,"East Blue",pocket::ink);
  sprite(v,0,Thumb,0,249,r.cy()+19,1);
  sprite(v,chopper,Thumb,0,302,r.cy()+19,1);
  sprite(v,1,Thumb,0,355,r.cy()+19,1);
}
// Return an actual pet ID only on explicit confirmation.
constexpr int backToRegions = -1;
inline int startTap(Voyage &s,int x,int y) {
  if (pages::back.hit(x,y)) return backToRegions;
  if (pages::left.hit(x,y)) s.select(-1);
  else if (pages::right.hit(x,y)) s.select(1);
  else if (go.hit(x,y)) return EAST_FIRST+s.hero;
  else for(int i=0;i<count;++i) if(portrait(i).hit(x,y)) s.hero=i;
  return 0;
}
}
