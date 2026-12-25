#pragma once
#include <stdio.h>
#include "dex.h"
struct Region { const char *name; uint16_t last; int16_t starters[3]; };
constexpr Region regions[]={
  {"Kanto",151,{1,4,7}}, {"Johto",251,{152,155,158}}, {"Hoenn",386,{252,255,258}},
  {"Sinnoh",493,{396,399,402}}, {"Unova",649,{504,507,510}}, {"Kalos",721,{390,393,387}},
  {"Alola",809,{708,711,714}}, {"Galar",898,{792,795,798}},
  {"Hisui",905,{708,155,510}}, {"Paldea",1025,{884,887,890}},
  {"East Blue",0,{985,986,991}}  // companions without a national number, always last
};
constexpr int AREA_COUNT=sizeof(regions)/sizeof(regions[0]);  // everything that can be visited or filtered
constexpr int REGION_COUNT=AREA_COUNT-1;                       // regions of the national list
inline bool inRegion(int id,int region) {
  if(id<1 || id>PET_COUNT || region<0 || region>AREA_COUNT) return false;
  if(!region) return true;
  if(region==AREA_COUNT || eastPet(id)) return region==AREA_COUNT && eastPet(id);
  return NATIONAL_ID[id]<=regions[region-1].last &&
         (region==1 || NATIONAL_ID[id]>regions[region-2].last);
}
// Number shown next to a name. NATIONAL_ID has no row for East Blue.
inline void dexNumber(char (&out)[8],int id) {
  if(eastPet(id)) snprintf(out,sizeof out,"EB%02u",(unsigned)(id-EAST_FIRST+1)%100u);
  else snprintf(out,sizeof out,"#%03d",id<1 || id>DEX_COUNT?0:(int)NATIONAL_ID[id]);
}
