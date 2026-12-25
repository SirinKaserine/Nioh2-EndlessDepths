#ifndef ENDLESS_HUD_COUNTER_RULES_HPP
#define ENDLESS_HUD_COUNTER_RULES_HPP
#include <cstdint>
namespace endless {
// A visit ends only when leaving the selected Depths session, not on death,
// rescue, a three-boss batch boundary or the native return upstairs.
struct VisitCounter {
 static constexpr uint32_t limit=1000000000;
 bool inside=false;uint32_t total=0,last_round=0,last_kills=0;
 void set_inside(bool value){if(inside==value)return;inside=value;total=last_round=last_kills=0;}
 void add(uint32_t count=1){if(inside)total=count>limit-total?limit:total+count;}
 bool confirm(uint32_t round,uint32_t kills){
  if(!inside||!round||!kills||round<last_round||(round==last_round&&kills<=last_kills))return false;
  add(round==last_round?kills-last_kills:kills);last_round=round;last_kills=kills;return true;
 }
};
inline uint32_t solo_boss_ordinal(uint32_t life_kills,bool alive,bool boss_present){
 return alive&&boss_present?(life_kills<VisitCounter::limit?life_kills+1:VisitCounter::limit):0;
}
}
#endif
