#pragma once
#include <array>
#include <cstdint>
#include <cstring>
#include <vector>
#include <algorithm>
namespace endless::coop {
struct NativePeer {uint64_t steam=0;int32_t slot=-1;bool host=false;};
struct NativeParty {
 int32_t network_state=-1;unsigned active_players=0,local_slot=0;
 std::array<uint8_t,4> active_flags{};
 uint64_t lobby=0,host=0;std::vector<NativePeer> peers;
 bool table_readable=false,stable=false;
};
inline bool individual_steam_id(uint64_t id){return (id>>56)==1&&((id>>52)&15)==1&&uint32_t(id)!=0;}
inline bool lobby_steam_id(uint64_t id){return (id>>56)==1&&((id>>52)&15)==8&&uint32_t(id)!=0;}
// The guest's current Steam lobby exists before a physical player slot is assigned.
// This probe is independent of the in-mission connection flags and peer table.
template<class Read> uint64_t read_lobby_identity(uintptr_t base,Read read){
 auto sample=[&]()->uint64_t{
  uintptr_t backend=0,room=0,identity=0;uint64_t id=0;
  if(!read(base+0x3328370,&backend,sizeof backend)||backend<65536||
     !read(backend+0x190,&room,sizeof room)||room<65536||
     !read(room+0x18,&identity,sizeof identity)||identity<65536||
     !read(identity+8,&id,sizeof id)||!lobby_steam_id(id))return 0;
  return id;
 };
 const auto id=sample();return id&&sample()==id?id:0;
}
// Reproduces native read paths, without invoking native functions or hooks:
// 107aec0/1076630: online state + active player slots.
// 37b9da..37ba08: backend+190 -> +18 -> +8 is the CURRENT lobby.
// backend+260 is a pending RequestLobbyData target, not the current lobby!
// 372bc5/37b330/373019..373067: backend+198 table, A8-byte rows,
// row+94 connection slot, row+A0 low bits==3 connected, row+8 Steam ID.
// 37b380/37bb45: table+18 (backend+1b0) is the current host row index.
template<class Read> NativeParty read_native_party(uintptr_t base,Read read){
 NativeParty out;
 auto value=[&](uintptr_t address,auto& target){return address>=65536&&read(address,&target,sizeof(target));};
 if(!value(base+0x1cef8f8,out.network_state))return out;
 uint8_t local=0;if(!value(base+0x1cef902,local)||local>3)return out;out.local_slot=local;
 for(unsigned i=0;i<4;++i)if(!value(base+0x1ceed4c+i*0x39c,out.active_flags[i]))return out;
 // Native GetExistOtherPlayerNum excludes the local physical slot. Count the
 // local participant once even if its connection bit is not set yet.
 if(out.network_state==14){out.active_players=1;for(unsigned i=0;i<4;++i)if(i!=local&&(out.active_flags[i]&1))++out.active_players;}
 uintptr_t backend=0;if(!value(base+0x3328370,backend)||backend<65536)return out;
 uintptr_t room=0,identity=0;
 if(value(backend+0x190,room)&&room>=65536&&value(room+0x18,identity)&&identity>=65536){uint64_t id=0;if(value(identity+8,id)&&lobby_steam_id(id))out.lobby=id;}
 int32_t capacity=0,host_index=-1;uintptr_t rows=0;
 if(!value(backend+0x198,capacity)||!value(backend+0x1a0,rows)||!value(backend+0x1b0,host_index)||capacity<0||capacity>16)return out;
 if(capacity&&rows<65536)return out;
 std::array<uint8_t,16*0xa8> bytes{};
 if(capacity&&!read(rows,bytes.data(),size_t(capacity)*0xa8))return out;
 out.table_readable=true;
 for(int i=0;i<capacity;++i){
  auto row=bytes.data()+i*0xa8;int32_t slot=-1;uint32_t flags=0;uint64_t id=0;
  std::memcpy(&slot,row+0x94,4);std::memcpy(&flags,row+0xa0,4);std::memcpy(&id,row+8,8);
  if(slot==-1||(flags&3)!=3)continue;
  if(!individual_steam_id(id)||std::find_if(out.peers.begin(),out.peers.end(),[&](const NativePeer& p){return p.steam==id;})!=out.peers.end()){out.peers.clear();out.table_readable=false;return out;}
  out.peers.push_back({id,slot,i==host_index});if(i==host_index)out.host=id;
 }
 uintptr_t backend_after=0,rows_after=0;int32_t capacity_after=0,state_after=-1;
 if(!value(base+0x3328370,backend_after)||backend_after!=backend||!value(backend+0x1a0,rows_after)||rows_after!=rows||
    !value(backend+0x198,capacity_after)||capacity_after!=capacity||!value(base+0x1cef8f8,state_after)||state_after!=out.network_state){out.peers.clear();out.table_readable=false;return out;}
 out.stable=true;return out;
}
inline std::vector<uint64_t> native_partners(const NativeParty& party,uint64_t self,bool host){
 if(!party.stable||!party.table_readable||party.network_state!=14||party.active_players<2||party.active_players>3||party.peers.size()!=party.active_players)return {};
 bool present=false;std::vector<uint64_t> result;
 for(const auto& peer:party.peers){if(peer.steam==self)present=true;else result.push_back(peer.steam);}
 if(!present||!party.host||(party.host==self)!=host)return {};
 if(!host)return {party.host};std::sort(result.begin(),result.end());return result;
}
}
