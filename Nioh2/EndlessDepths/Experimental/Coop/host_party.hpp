#pragma once
#include "protocol.hpp"
namespace endless::coop {
// One protocol session per guest. Every guest must acknowledge the same batch;
// a fast second player cannot start loading/spawning ahead of the third.
class HostParty {
 std::vector<Session> sessions;
 public:
 HostParty(unsigned players,uint64_t nonce,const std::array<uint8_t,32>& fingerprint){
  if(players==2||players==3)for(unsigned i=1;i<players;++i)sessions.emplace_back(true,nonce,fingerprint);
 }
 size_t guests()const{return sessions.size();}
 Session& guest(size_t index){return sessions.at(index);}
 const Session& guest(size_t index)const{return sessions.at(index);}
 bool ready()const{return !sessions.empty()&&std::all_of(sessions.begin(),sessions.end(),[](const Session& s){return s.ready&&s.phase!=Phase::Failed;});}
 bool aligned()const{
  if(sessions.empty())return false;const auto& first=sessions.front();
  return std::all_of(sessions.begin(),sessions.end(),[&](const Session& s){return s.phase==first.phase&&s.round==first.round&&s.batch==first.batch&&s.bosses==first.bosses&&s.kills==first.kills&&s.encounter==first.encounter&&s.history==first.history;});
 }
 Phase phase()const{return aligned()?sessions.front().phase:Phase::Failed;}
 bool offer(const std::array<uint32_t,3>& ids){
  if(!ready()||!aligned()||phase()!=Phase::Idle||!sessions.front().valid_batch(ids)||sessions.front().batch==UINT32_MAX)return false;
  for(auto& s:sessions)if(!s.offer(ids)){fail();return false;}return true;
 }
 bool commit(bool local_prepared){
  if(!local_prepared||!ready()||!aligned()||phase()!=Phase::Preparing||!std::all_of(sessions.begin(),sessions.end(),[](const Session& s){return s.prepared;}))return false;
  for(auto& s:sessions)if(!s.commit()){fail();return false;}return true;
 }
 bool start(bool local_loaded){
  if(!local_loaded||!ready()||!aligned()||phase()!=Phase::Loading||!std::all_of(sessions.begin(),sessions.end(),[](const Session& s){return s.loaded;}))return false;
  for(auto& s:sessions)if(!s.start()){fail();return false;}return true;
 }
 bool begin_encounter(uint32_t ordinal){
  if(!ready()||!aligned()||phase()!=Phase::Fighting||ordinal!=sessions.front().encounter+1||ordinal>3||sessions.front().batch_kills+1!=ordinal)return false;
  for(auto& s:sessions)if(!s.begin_encounter(ordinal)){fail();return false;}return true;
 }
 bool kill(){
  if(!ready()||!aligned()||phase()!=Phase::Fighting||!sessions.front().encounter||sessions.front().batch_kills+1!=sessions.front().encounter||sessions.front().kills==UINT32_MAX)return false;
  for(auto& s:sessions)if(!s.kill()){fail();return false;}return true;
 }
 // Call on native expedition FAILURE, never merely when one participant falls.
 bool retry(){
  if(!ready()||!aligned()||phase()==Phase::Retrying||sessions.front().round==UINT32_MAX)return false;
  for(auto& s:sessions)if(!s.retry()){fail();return false;}return true;
 }
 bool finish_retry(bool local_in_preparation){
  if(!local_in_preparation||!ready()||!aligned()||phase()!=Phase::Retrying||!std::all_of(sessions.begin(),sessions.end(),[](const Session& s){return s.retry_ready;}))return false;
  for(auto& s:sessions)if(!s.finish_retry()){fail();return false;}return true;
 }
 void fail(){for(auto& s:sessions){s.phase=Phase::Failed;s.ready=false;}}
};
}
