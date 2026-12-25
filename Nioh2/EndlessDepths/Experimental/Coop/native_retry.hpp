#pragma once
#include <cstdint>

namespace endless::coop {
// Protocol Retry requests a native game-over decision. It must not directly
// resurrect an actor or zero a Tokoyo object containing native resources.
struct NativeRetryGate {
 uint32_t round=0;
 bool reset_seen=false,gauge_restored=false,complete=false;
 void request(uint32_t next_round){if(next_round==round)return;round=next_round;reset_seen=gauge_restored=complete=false;}
 bool pending()const{return round&&!complete;}
 bool select_retry(bool finalized,bool active)const{return pending()&&!reset_seen&&active&&finalized;}
 bool allow_native_branch()const{return pending()&&!reset_seen;}
 void native_reset(){if(pending())reset_seen=true;}
 bool preparation(bool active,bool failed,bool player_alive,bool near_spawn,int started)const{
  return pending()&&reset_seen&&active&&!failed&&player_alive&&near_spawn&&started<0;
 }
 bool acknowledge(bool preparation_ready,bool gauge_full){
  if(!preparation_ready||!gauge_full)return false;complete=true;return true;
 }
};
}
