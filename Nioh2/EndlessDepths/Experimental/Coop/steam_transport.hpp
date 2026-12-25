#pragma once
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdint>
#include <array>
#include "protocol.hpp"
#include "room_control.hpp"

namespace endless::coop {
// Uses the game's existing Steam lifetime. Never Init/Shutdown/RunCallbacks,
// never reads game packets, and never closes the game's P2P session.
class SteamTransport {
 using Getter=void*(*)();
 using UserId=uint64_t(*)(void*);
 using Members=int(*)(void*,uint64_t);
 using Member=uint64_t(*)(void*,uint64_t,int);
 using Owner=uint64_t(*)(void*,uint64_t);
 using Send=bool(*)(void*,uint64_t,const void*,uint32_t,int,int);
 using Available=bool(*)(void*,uint32_t*,int);
 using Read=bool(*)(void*,void*,uint32_t,uint32_t*,uint64_t*,int);
 using CloseChannel=bool(*)(void*,uint64_t,int);
 void* networking=nullptr;void* matchmaking=nullptr;void* user=nullptr;
 UserId user_id=nullptr;Members members=nullptr;Member member=nullptr;Owner lobby_owner=nullptr;
 Send send_packet=nullptr;Available available=nullptr;Read read_packet=nullptr;CloseChannel close_channel=nullptr;
 public:
 #ifdef ENDLESS_COOP_BATTLE
 static constexpr int channel=0x454f; // Battle traffic never consumes the old diagnostic channel.
 #else
 static constexpr int channel=0x454e; // Separate from the game's observed channel 0.
 #endif
 uint64_t self=0;
 const char* persona(uint64_t id)const{
  using FriendName=const char*(*)(void*,uint64_t);
  static auto dll=GetModuleHandleW(L"steam_api64.dll");
  static auto getter=reinterpret_cast<Getter>(GetProcAddress(dll,"SteamAPI_SteamFriends_v017"));
  static auto name=reinterpret_cast<FriendName>(GetProcAddress(dll,"SteamAPI_ISteamFriends_GetFriendPersonaName"));
  auto friends=getter?getter():nullptr;return friends&&name?name(friends,id):nullptr;
 }
 bool initialize(){
  auto dll=GetModuleHandleW(L"steam_api64.dll");if(!dll)return false;
  auto sym=[&](const char* name){return GetProcAddress(dll,name);};
  auto net=reinterpret_cast<Getter>(sym("SteamAPI_SteamNetworking_v006"));
  auto mm=reinterpret_cast<Getter>(sym("SteamAPI_SteamMatchmaking_v009"));
  auto usr=reinterpret_cast<Getter>(sym("SteamAPI_SteamUser_v021"));
  user_id=reinterpret_cast<UserId>(sym("SteamAPI_ISteamUser_GetSteamID"));
  members=reinterpret_cast<Members>(sym("SteamAPI_ISteamMatchmaking_GetNumLobbyMembers"));
  member=reinterpret_cast<Member>(sym("SteamAPI_ISteamMatchmaking_GetLobbyMemberByIndex"));
  lobby_owner=reinterpret_cast<Owner>(sym("SteamAPI_ISteamMatchmaking_GetLobbyOwner"));
  send_packet=reinterpret_cast<Send>(sym("SteamAPI_ISteamNetworking_SendP2PPacket"));
  available=reinterpret_cast<Available>(sym("SteamAPI_ISteamNetworking_IsP2PPacketAvailable"));
  read_packet=reinterpret_cast<Read>(sym("SteamAPI_ISteamNetworking_ReadP2PPacket"));
  close_channel=reinterpret_cast<CloseChannel>(sym("SteamAPI_ISteamNetworking_CloseP2PChannelWithUser"));
  if(!net||!mm||!usr||!user_id||!members||!member||!lobby_owner||!send_packet||!available||!read_packet||!close_channel)return false;
  networking=net();matchmaking=mm();user=usr();
  if(!networking||!matchmaking||!user)return false;
  self=user_id(user);return self!=0;
 }
 int party_size(uint64_t lobby)const{return lobby&&matchmaking?members(matchmaking,lobby):0;}
 uint64_t owner(uint64_t lobby)const{return lobby&&matchmaking?lobby_owner(matchmaking,lobby):0;}
 RoomView room(uint64_t lobby)const{
  if(!lobby||!matchmaking)return {};
  int count=party_size(lobby);auto host=owner(lobby);if(count<1||count>3||!host)return {};
  std::vector<uint64_t> ids;ids.reserve(unsigned(count));
  for(int i=0;i<count;++i)ids.push_back(member(matchmaking,lobby,i));
  if(count!=party_size(lobby)||host!=owner(lobby))return {};
  return room_view(lobby,host,self,std::move(ids));
 }
 uint64_t partner(uint64_t lobby)const{
  if(party_size(lobby)!=2)return 0;
  auto a=member(matchmaking,lobby,0),b=member(matchmaking,lobby,1);
  if(!a||!b||a==b)return 0;return a==self?b:b==self?a:0;
 }
 std::vector<uint64_t> roster(uint64_t lobby)const{
  auto count=party_size(lobby);if(count<2||count>3)return {};
  std::vector<uint64_t> ids;bool present=false;
  for(int i=0;i<count;++i){auto id=member(matchmaking,lobby,i);if(!id||std::find(ids.begin(),ids.end(),id)!=ids.end())return {};ids.push_back(id);present|=id==self;}
  if(!present)return {};std::sort(ids.begin(),ids.end());return ids;
 }
 std::vector<uint64_t> partners(uint64_t lobby,bool host)const{
  auto count=party_size(lobby);if(count<2||count>3)return {};
  std::vector<uint64_t> ids;bool present=false;auto host_id=owner(lobby);bool host_present=false;
  for(int i=0;i<count;++i){auto id=member(matchmaking,lobby,i);if(!id||std::find(ids.begin(),ids.end(),id)!=ids.end())return {};ids.push_back(id);present|=id==self;host_present|=id==host_id;}
  if(!present||!host_present||host!=(host_id==self))return {};
  if(!host)return {host_id};
  ids.erase(std::remove(ids.begin(),ids.end(),self),ids.end());std::sort(ids.begin(),ids.end());return ids;
 }
 bool send(uint64_t peer,const Packet& packet){
  auto bytes=encode(packet);return peer&&peer!=self&&send_packet(networking,peer,bytes.data(),uint32_t(bytes.size()),2,channel);
 }
 // At most eight packets per poll; allocations are bounded even for malformed input.
 template<class Receive> void poll(uint64_t expected_peer,Receive receive){
  poll(std::vector<uint64_t>{expected_peer},[&](uint64_t,const Packet& packet){receive(packet);});
 }
 template<class Receive> void poll(const std::vector<uint64_t>& expected_peers,Receive receive){
  std::array<uint8_t,4096> data{};
  for(int i=0;i<8;++i){
   uint32_t size=0,got=0;uint64_t sender=0;
   if(!available(networking,&size,channel))return;
   if(size>data.size())return; // Do not allocate attacker-controlled sizes or consume game traffic.
   if(!read_packet(networking,data.data(),uint32_t(data.size()),&got,&sender,channel))return;
   Packet packet;if(std::find(expected_peers.begin(),expected_peers.end(),sender)!=expected_peers.end()&&decode(data.data(),got,packet))receive(sender,packet);
  }
 }
 void close(uint64_t peer){if(networking&&peer)close_channel(networking,peer,channel);}
};
}
