#pragma once
#include "dex.h"
struct Region { const char *name; uint16_t last; int16_t starters[3]; };
constexpr Region regions[]={
  {"Kanto",151,{1,4,7}}, {"Johto",251,{152,155,158}}, {"Hoenn",386,{252,255,258}},
  {"Sinnoh",493,{396,399,402}}, {"Unova",649,{504,507,510}}, {"Kalos",721,{390,393,387}},
  {"Alola",809,{708,711,714}}, {"Galar",898,{792,795,798}},
  {"Hisui",905,{708,155,510}}, {"Paldea",1025,{884,887,890}}
};
constexpr int REGION_COUNT=sizeof(regions)/sizeof(regions[0]);
inline bool inRegion(int id,int region) {
  if(id<1 || id>DEX_COUNT || region<0 || region>REGION_COUNT) return false;
  return !region || (NATIONAL_ID[id]<=regions[region-1].last &&
                     (region==1 || NATIONAL_ID[id]>regions[region-2].last));
}
