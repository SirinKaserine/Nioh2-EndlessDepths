#pragma once
#include <cstdint>
namespace endless::coop {
// 107aec0/1076630 both use this native network state. owner+1d40 is a role
// field, NOT an online flag: a connected expedition host can still have zero.
// Keep solo disabled during a native expedition/disconnect transition too.
inline bool guest_lobby_state(int state){return state==6||state==7;}
template<class Read> bool network_context(uintptr_t base,uintptr_t owner,Read read,bool verified_guest_lobby=false){
 int32_t state=-1,role=0;uint8_t expedition=0;
 if(!read(base+0x1cef8f8,&state,sizeof state))return true;
 if(state==14)return true; // Lobby, load, dock and arena: no peer scan needed.
 if(owner<65536)return true; // Unknown state must not resume a saved solo pool.
 if(verified_guest_lobby&&guest_lobby_state(state)){
  int32_t world=-1;
  if(read(owner+0x21b8,&world,sizeof world)&&world==0)return true;
 }
 if(!read(owner+0x1d40,&role,sizeof role)||!read(owner+0x2040,&expedition,sizeof expedition))return true;
 return role!=0||expedition!=0;
}
inline bool network_depth_enabled(bool selected,bool ready,int floor){return selected&&ready&&floor==134;}
// An already-running vanilla mission must not be adopted halfway through a fight.
inline bool arm_from_lobby(bool ready,int world){return ready&&world==0;}

// While a mod session is halted the native exit/failure state machine must
// still process upstairs, load and defeat transitions on both endpoints.
inline bool release_native_after_halt(int world,bool entered,bool game_over,bool failure){
 return world!=3||!entered||game_over||failure;
}
// On departure the native guest flags can all be clear for one frame.
// Preserve only an already authorized session while the flags settle.
struct DepartureHandoff {
 enum class Route { Offline, Waiting, Online };
 static constexpr uint64_t grace_ms=2000;
 bool waiting=false;
 uint64_t since=0;
 Route update(bool native_online,bool authorized,uint64_t now){
  if(native_online||!authorized){
   waiting=false;
   return native_online?Route::Online:Route::Offline;
  }
  if(!waiting){waiting=true;since=now;}
  waiting=now-since<grace_ms;
  return waiting?Route::Waiting:Route::Offline;
 }
};
}
