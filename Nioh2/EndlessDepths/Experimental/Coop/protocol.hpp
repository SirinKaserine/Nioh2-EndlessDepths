#pragma once
// Two-player control protocol. No actor addresses or native save data go on wire.
#include <array>
#include <cstdint>
#include <cstring>
#include <vector>
#include <algorithm>
#include "../../Source/boss_catalog.hpp"
#include "../../Source/rules.hpp"

namespace endless::coop {
constexpr uint32_t magic=0x50434e45; // ENCP, little endian
constexpr uint16_t version=4;
enum class Kind:uint16_t {Hello=1,Prepare,Prepared,Commit,Loaded,Start,Encounter,Kill,Retry,RetryReady,Heartbeat,Abort,Profile,Ping,Pong,RetryComplete,Activate};
enum class Phase {Handshake,Idle,Preparing,Loading,Fighting,Retrying,Failed};
enum class Result {Rejected,Duplicate,Accepted};
// Explicit serialization below avoids compiler packing/ABI dependencies.
struct Packet {
 Kind kind=Kind::Hello;
 uint64_t host_nonce=0,guest_nonce=0;
 uint32_t round=0,batch=0,ordinal=0,kills=0;
 std::array<uint32_t,3> bosses{};
 std::array<uint8_t,32> compatibility{};
 uint32_t host=0,opening_motion=177;
 uint64_t account=0,stamp=0;
 uint32_t best=0,runs=0,revision=0;
};
constexpr size_t wire_size=124;
using Wire=std::array<uint8_t,wire_size>;
inline Wire encode(const Packet& p){
 Wire out{};size_t n=0;
 auto emit=[&](uint64_t value,unsigned bytes){for(unsigned i=0;i<bytes;++i)out[n++]=uint8_t(value>>(i*8));};
 emit(magic,4);emit(version,2);emit(uint16_t(p.kind),2);emit(wire_size,4);
 emit(p.host_nonce,8);emit(p.guest_nonce,8);emit(p.round,4);emit(p.batch,4);emit(p.ordinal,4);emit(p.kills,4);
 for(auto id:p.bosses)emit(id,4);
 for(auto byte:p.compatibility)emit(byte,1);
 emit(p.host,4);emit(p.account,8);emit(p.stamp,8);emit(p.best,4);emit(p.runs,4);emit(p.revision,4);emit(p.opening_motion,4);return out;
}
inline bool decode(const void* data,size_t bytes,Packet& out){
 if(!data||bytes!=wire_size)return false;
 const auto* b=static_cast<const uint8_t*>(data);size_t n=0;
 auto take=[&](unsigned count){uint64_t value=0;for(unsigned i=0;i<count;++i)value|=uint64_t(b[n++])<<(8*i);return value;};
 if(take(4)!=magic||take(2)!=version)return false;
 auto kind=take(2);if(kind<1||kind>uint16_t(Kind::Activate)||take(4)!=wire_size)return false;
 Packet p;p.kind=Kind(kind);p.host_nonce=take(8);p.guest_nonce=take(8);
 p.round=uint32_t(take(4));p.batch=uint32_t(take(4));p.ordinal=uint32_t(take(4));p.kills=uint32_t(take(4));
 for(auto& id:p.bosses)id=uint32_t(take(4));for(auto& byte:p.compatibility)byte=uint8_t(take(1));
 p.host=uint32_t(take(4));if(p.host>1)return false;
 p.account=take(8);p.stamp=take(8);p.best=uint32_t(take(4));p.runs=uint32_t(take(4));p.revision=uint32_t(take(4));p.opening_motion=uint32_t(take(4));if(p.opening_motion<177||p.opening_motion>179)return false;out=p;return true;
}

struct Session {
 bool host=false,ready=false,prepared=false,loaded=false,retry_ready=false;
 uint64_t local_nonce=0,peer_nonce=0;
 std::array<uint8_t,32> compatibility{};
 Phase phase=Phase::Handshake;
 uint32_t round=0,batch=0,encounter=0,kills=0,batch_kills=0;
 std::array<uint32_t,3> bosses{};
 std::vector<uint32_t> history;

 Session(bool is_host,uint64_t nonce,std::array<uint8_t,32> fingerprint):host(is_host),local_nonce(nonce),compatibility(fingerprint){if(!nonce)phase=Phase::Failed;}
 Packet packet(Kind kind)const{
  Packet p;p.kind=kind;p.host=host;p.host_nonce=host?local_nonce:peer_nonce;p.guest_nonce=host?peer_nonce:local_nonce;
  p.compatibility=compatibility;p.round=round;p.batch=batch;p.bosses=bosses;p.ordinal=encounter;p.kills=kills;return p;
 }
 bool matches(const Packet& p)const{
  return ready&&p.host==unsigned(!host)&&p.compatibility==compatibility&&
   p.host_nonce==(host?local_nonce:peer_nonce)&&p.guest_nonce==(host?peer_nonce:local_nonce);
 }
 bool valid_batch(const std::array<uint32_t,3>& ids)const{
  auto simulated=history;
  for(auto id:ids){if(!boss(id)||std::find(simulated.begin(),simulated.end(),id)!=simulated.end())return false;remember(simulated,id,10);}
  return map_batch(std::vector<uint32_t>(ids.begin(),ids.end())).valid;
 }
 bool offer(const std::array<uint32_t,3>& ids){
  if(!host||!ready||phase!=Phase::Idle||!valid_batch(ids)||batch==UINT32_MAX)return false;
  if(!round)round=1;++batch;bosses=ids;encounter=batch_kills=0;prepared=loaded=false;phase=Phase::Preparing;return true;
 }
 bool commit(){if(!host||phase!=Phase::Preparing||!prepared)return false;phase=Phase::Loading;return true;}
 bool start(){if(!host||phase!=Phase::Loading||!loaded)return false;phase=Phase::Fighting;return true;}
 bool begin_encounter(uint32_t ordinal){
  if(!host||phase!=Phase::Fighting||ordinal!=encounter+1||ordinal>3||batch_kills+1!=ordinal)return false;
  encounter=ordinal;remember(history,bosses[ordinal-1],10);return true;
 }
 bool kill(){
  if(!host||phase!=Phase::Fighting||!encounter||batch_kills+1!=encounter||kills==UINT32_MAX)return false;
  ++kills;++batch_kills;if(batch_kills==3)phase=Phase::Idle;return true;
 }
 bool retry(){
  if(!host||!ready||phase==Phase::Failed||phase==Phase::Retrying||round==UINT32_MAX)return false;
  round=round?round+1:1;batch=encounter=kills=batch_kills=0;bosses={};prepared=loaded=retry_ready=false;phase=Phase::Retrying;return true;
 }
 bool finish_retry(){if(!host||phase!=Phase::Retrying||!retry_ready)return false;phase=Phase::Idle;return true;}

 Result receive(const Packet& p){
  if(phase==Phase::Failed)return Result::Rejected;
  if(p.kind==Kind::Hello){
   if(p.host!=unsigned(!host)||p.compatibility!=compatibility)return Result::Rejected;
   auto theirs=host?p.guest_nonce:p.host_nonce,echo=host?p.host_nonce:p.guest_nonce;
   // A fresh visit must not bind to a Hello from the previous mission. An
   // unconfirmed candidate may be replaced: only a reply echoing our fresh
   // nonce proves that this peer has seen the current handshake.
   if(!theirs||(echo&&echo!=local_nonce)||(ready&&peer_nonce!=theirs)||(!round&&p.round))return Result::Rejected;
   peer_nonce=theirs;if(echo==local_nonce){ready=true;if(phase==Phase::Handshake)phase=Phase::Idle;}
   return Result::Accepted;
  }
  if(!matches(p))return Result::Rejected;
  if(p.kind==Kind::Activate){
   // Only the host may authorize a fully modded party. A guest completing
   // its pairwise handshake says nothing about a third member's readiness.
   return !host&&round==0&&p.round==0&&p.batch==0&&p.ordinal==0&&p.kills==0&&p.bosses==std::array<uint32_t,3>{}?Result::Accepted:Result::Rejected;
  }
  if(p.kind==Kind::Abort){phase=Phase::Failed;ready=false;return Result::Accepted;}
  if(p.kind==Kind::Heartbeat)return p.round==round&&p.batch==batch?Result::Accepted:Result::Rejected;
  if(p.kind==Kind::RetryComplete){
   if(host||p.round!=round||p.batch||p.ordinal||p.kills||p.bosses!=std::array<uint32_t,3>{})return Result::Rejected;
   if(phase==Phase::Idle)return Result::Duplicate;
   if(phase!=Phase::Retrying)return Result::Rejected;
   phase=Phase::Idle;return Result::Accepted;
  }
  if(p.kind==Kind::Retry){
   if(host||p.round==0||p.batch||p.ordinal||p.kills||p.bosses!=std::array<uint32_t,3>{})return Result::Rejected;
   if(p.round==round&&phase==Phase::Retrying)return Result::Duplicate;
   if(p.round!=(round?round+1:1))return Result::Rejected;
   round=p.round;batch=encounter=kills=batch_kills=0;bosses={};prepared=loaded=false;phase=Phase::Retrying;return Result::Accepted;
  }
  if(p.kind==Kind::RetryReady){
   if(!host||phase!=Phase::Retrying||p.round!=round||p.batch||p.kills||p.ordinal)return Result::Rejected;
   retry_ready=true;return Result::Accepted;
  }
  if(p.kind==Kind::Prepare){
   if(host||p.round!=(round?round:1)||p.ordinal||p.kills!=kills)return Result::Rejected;
   if(p.batch==batch&&p.bosses==bosses&&phase==Phase::Preparing)return Result::Duplicate;
   if((phase!=Phase::Idle&&phase!=Phase::Retrying)||p.batch!=batch+1||!valid_batch(p.bosses))return Result::Rejected;
   round=p.round;batch=p.batch;bosses=p.bosses;encounter=batch_kills=0;prepared=loaded=false;phase=Phase::Preparing;return Result::Accepted;
  }
  if(p.round!=round||p.batch!=batch||p.bosses!=bosses)return Result::Rejected;
  switch(p.kind){
   case Kind::Prepared:if(!host||phase!=Phase::Preparing||p.kills!=kills)return Result::Rejected;prepared=true;return Result::Accepted;
   case Kind::Commit:if(host||p.kills!=kills)return Result::Rejected;if(phase==Phase::Loading)return Result::Duplicate;if(phase!=Phase::Preparing)return Result::Rejected;phase=Phase::Loading;return Result::Accepted;
   case Kind::Loaded:if(!host||phase!=Phase::Loading||p.kills!=kills)return Result::Rejected;loaded=true;return Result::Accepted;
   case Kind::Start:if(host||p.kills!=kills)return Result::Rejected;if(phase==Phase::Fighting)return Result::Duplicate;if(phase!=Phase::Loading)return Result::Rejected;phase=Phase::Fighting;return Result::Accepted;
   case Kind::Encounter:
    if(host||phase!=Phase::Fighting||p.kills!=kills)return Result::Rejected;
    if(p.ordinal==encounter&&encounter)return Result::Duplicate;
    if(p.ordinal!=encounter+1||p.ordinal>3||batch_kills+1!=p.ordinal)return Result::Rejected;
    encounter=p.ordinal;remember(history,bosses[encounter-1],10);return Result::Accepted;
   case Kind::Kill:
    if(host||p.ordinal!=encounter||!encounter||p.kills==0)return Result::Rejected;
    if(p.kills==kills&&batch_kills==encounter)return Result::Duplicate;
    if(phase!=Phase::Fighting||p.kills!=kills+1||batch_kills+1!=encounter)return Result::Rejected;
    kills=p.kills;++batch_kills;if(batch_kills==3)phase=Phase::Idle;return Result::Accepted;
   default:return Result::Rejected;
  }
 }
};
}
