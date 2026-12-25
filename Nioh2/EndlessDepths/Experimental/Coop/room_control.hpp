#pragma once
#include <algorithm>
#include <cstdint>
#include <vector>
namespace endless::coop {
struct RoomView {
 bool known=false;
 uint64_t lobby=0,host=0;
 std::vector<uint64_t> roster;
};
inline RoomView room_view(uint64_t lobby,uint64_t host,uint64_t self,std::vector<uint64_t> ids){
 if(!host||!self||ids.empty()||ids.size()>3)return {};
 std::sort(ids.begin(),ids.end());
 if(!ids.front()||std::adjacent_find(ids.begin(),ids.end())!=ids.end()||
    !std::binary_search(ids.begin(),ids.end(),self)||!std::binary_search(ids.begin(),ids.end(),host))return {};
 return {true,lobby,host,std::move(ids)};
}
inline bool same_room(const RoomView& a,const RoomView& b){
 // A temporarily absent lobby pointer is not evidence of a different room.
 return a.known&&b.known&&a.host==b.host&&a.roster==b.roster&&(!a.lobby||!b.lobby||a.lobby==b.lobby);
}
enum class RoomAction {Keep,Clear,Bind,Halt};
inline RoomAction room_action(const RoomView& observed,const RoomView& bound,bool has_session,bool lobby_screen){
 if(!observed.known)return RoomAction::Keep; // Missing snapshot: heartbeat timeout remains authoritative.
 bool changed=!same_room(observed,bound);
 if(!lobby_screen)return has_session&&changed?RoomAction::Halt:RoomAction::Keep;
 if(observed.roster.size()<2)return RoomAction::Clear;
 return !has_session||changed?RoomAction::Bind:RoomAction::Keep;
}
struct VisitBoundary {
 bool entered=false;
 bool update(bool scoped,int world){
  if(scoped&&world>=1&&world<=4)entered=true;
  if(entered&&world==0){entered=false;return true;}
  return false;
 }
};
}
