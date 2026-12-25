#pragma once
#include "host_party.hpp"
#include <memory>
#include <random>
#include "battle_rules.hpp"

namespace endless::coop {
// Runs on the game's owning update thread. The adapter is the only component
// permitted to touch native actors, inventories, scene loading or retry state.
// Unlike Rehearsal, elapsed time NEVER creates an encounter, kill or retry.
template<class Network, class Native> class BattleSession {
 Network& net;Native& native;bool host_;
 std::vector<uint64_t> peers;std::vector<uint64_t> last_rx;
 std::unique_ptr<HostParty> party;std::unique_ptr<Session> client;
 std::mt19937 rng;uint64_t hello_at=0,barrier_at=0;
 bool announced=false,activated_=false,failed_=false,prepared_local=false,loaded_local=false;
 bool load_requested=false,start_applied=false,retry_requested=false,retry_acked=false;
 uint32_t opening_motion=177;
 uint32_t rewarded_round=0,rewarded_kills=0,applied_encounter=0;
 std::array<AccountRecord,3> records{};
 std::array<uint32_t,3> record_revisions{};
 std::array<uint64_t,2> ping_sent{};
 uint64_t meta_at=0,records_retry_at=0;uint32_t revision=1;bool records_dirty=false;
 uint32_t hello_sent=0,hello_received=0,hello_mismatches=0;
 bool transmit(uint64_t peer,const Packet& packet){
  if(failed_)return false;
  if(net.send(peer,packet)){if(packet.kind==Kind::Hello)++hello_sent;return true;}
  native.send_failed(peer);
  // Steam reliable sends can fail before being queued. Periodic metadata
  // will retry naturally; a lost one-shot control must stop progression.
  if(packet.kind!=Kind::Hello&&packet.kind!=Kind::Heartbeat&&packet.kind!=Kind::Profile&&
     packet.kind!=Kind::Ping&&packet.kind!=Kind::Pong)fail("coop_control_send_failed");
  return false;
 }
 size_t record_index(uint64_t id){
  for(size_t i=0;i<records.size();++i)if(records[i].steam==id)return i;
  for(size_t i=0;i<records.size();++i)if(!records[i].steam)return i;
  return records.size();
 }
 bool profiles_ready()const{
  unsigned n=0;for(const auto& r:records)if(r.steam)++n;
  return !host_||n==peers.size()+1;
 }
 void publish_records(uint64_t now){
  bool sent=true;
  for(const auto& r:records)if(r.steam){
   native.account_update(r);
   if(host_)for(size_t i=0;i<peers.size();++i){auto p=node(i).packet(Kind::Profile);p.account=r.steam;p.best=r.best;p.runs=r.runs;p.revision=revision;if(!transmit(peers[i],p))sent=false;}
  }
  records_dirty=!sent;records_retry_at=sent?0:now+2000;
 }
 void metadata(uint64_t now){
  if(now-meta_at>=2000){
   meta_at=now;
   for(size_t i=0;i<peers.size();++i){auto p=node(i).packet(Kind::Ping);p.stamp=now;ping_sent[i]=now;transmit(peers[i],p);}
   if(!host_){auto p=node().packet(Kind::Profile);auto r=native.account_record();p.account=net.self;p.best=r.best;p.runs=r.runs;transmit(peers[0],p);}
  }
  if(host_&&records_dirty&&now>=records_retry_at)publish_records(now);
 }
 Session& node(size_t i=0){return host_?party->guest(i):*client;}
 void send(size_t i,Kind kind){
  auto p=node(i).packet(kind);if(kind==Kind::Prepare)p.opening_motion=opening_motion;
  transmit(peers[i],p);
 }
 void all(Kind kind){for(size_t i=0;i<peers.size()&&!failed_;++i)send(i,kind);}
 void reset_batch(uint64_t now){
  prepared_local=loaded_local=load_requested=start_applied=false;applied_encounter=0;barrier_at=now;
 }
 void reward(){
  const auto& s=node();if(s.round==rewarded_round&&s.kills<=rewarded_kills)return;
  if(!s.kills)return;rewarded_round=s.round;rewarded_kills=s.kills;
  // Each endpoint replenishes only its own inventory. Native adapter checks
  // local survival before healing, and never rewards the same kill twice.
  native.reward_local(s.round,s.kills);
  if(host_){for(auto& r:records)if(r.steam){r.best=std::max(r.best,s.kills);native.account_update(r);}++revision;records_dirty=true;}
 }
 void receive(uint64_t sender,const Packet& p,uint64_t now){
  auto it=std::find(peers.begin(),peers.end(),sender);if(it==peers.end())return;
  auto i=size_t(it-peers.begin());
  if(p.kind==Kind::Hello){
   ++hello_received;
   if(p.compatibility!=node(i).compatibility)++hello_mismatches;
  }
  if(p.kind==Kind::Profile||p.kind==Kind::Ping||p.kind==Kind::Pong){
   if(!node(i).matches(p)){native.rejected(unsigned(p.kind));return;}
   if(p.kind==Kind::Ping){auto reply=node(i).packet(Kind::Pong);reply.stamp=p.stamp;transmit(sender,reply);last_rx[i]=now;return;}
   if(p.kind==Kind::Pong){if(p.stamp&&p.stamp==ping_sent[i]&&now>=p.stamp&&now-p.stamp<=15000){native.latency(sender,unsigned(now-p.stamp));ping_sent[i]=0;last_rx[i]=now;}return;}
   AccountRecord r{p.account,p.best,p.runs};
   if(!valid_record(r)||(host_&&(r.steam!=sender||p.revision))||(!host_&&!p.revision)){native.rejected(unsigned(p.kind));return;}
   auto slot=record_index(r.steam);if(slot==records.size())return;
   last_rx[i]=now;
   if(host_){
    // A guest submits only its own baseline. Later host-confirmed kills and
    // completed rounds cannot be rolled back or incremented by repeated offers.
    if(!records[slot].steam){records[slot]=r;++revision;records_dirty=true;}
   }else if(p.revision>record_revisions[slot]){records[slot]=r;record_revisions[slot]=p.revision;native.account_update(r);}
   return;
  }
  auto result=node(i).receive(p);
  if(result==Result::Rejected){native.rejected(unsigned(p.kind));return;}
  last_rx[i]=now;
  if(p.kind==Kind::Abort){fail("peer_abort",false);return;}
  if(p.kind==Kind::Hello&&!announced)send(i,Kind::Hello);
  if(p.kind==Kind::Activate)activated_=true;
  if(host_)return;
  if(p.kind==Kind::Prepare&&result==Result::Accepted){opening_motion=p.opening_motion;reset_batch(now);}
  if(p.kind==Kind::Start&&result==Result::Accepted&&!start_applied){
   if(!loaded_local){fail("start_before_load");return;}
   native.start(p.round,p.batch,false);start_applied=true;barrier_at=0;
  }
  if(p.kind==Kind::Encounter&&result==Result::Accepted&&p.ordinal>applied_encounter){
   if(!start_applied){fail("encounter_before_start");return;}
   native.encounter_from_host(p.round,p.batch,p.ordinal);applied_encounter=p.ordinal;
  }
  if(p.kind==Kind::Kill&&result==Result::Accepted)reward();
  if(p.kind==Kind::Retry&&result==Result::Accepted){
   reset_batch(now);retry_requested=retry_acked=false;rewarded_round=p.round;rewarded_kills=0;
  }
 }
 void barrier(uint64_t now){
  auto& s=node();
  if(s.phase==Phase::Preparing){
   if(!prepared_local)prepared_local=native.prepare(s.round,s.batch,s.bosses,opening_motion);
   if(host_){if(party->commit(prepared_local)){all(Kind::Commit);barrier_at=now;}}
   else if(prepared_local&&!s.prepared){s.prepared=true;send(0,Kind::Prepared);}
  }
  if(s.phase==Phase::Loading){
   if(!load_requested){native.load(s.round,s.batch);load_requested=true;}
   loaded_local=native.loaded(s.round,s.batch);
   if(host_){if(party->start(loaded_local)){all(Kind::Start);barrier_at=0;}}
   else if(loaded_local&&!s.loaded){s.loaded=true;send(0,Kind::Loaded);}
  }
  if(s.phase==Phase::Retrying){
   if(!retry_requested){native.retry(s.round);retry_requested=true;}
   bool upstairs=native.in_preparation(s.round);
   if(host_){if(party->finish_retry(upstairs)){
    // Exactly one completion for a real all-player native return. Disconnect,
    // room creation, matchmaking and merely emptying the gauge do not count.
    for(auto& r:records)if(r.steam&&r.runs<record_limit)++r.runs;
    ++revision;records_dirty=true;publish_records(now);all(Kind::RetryComplete);
    native.round_complete(s.round-1);retry_requested=false;barrier_at=0;
   }}
   else if(upstairs&&!retry_acked){send(0,Kind::RetryReady);retry_acked=true;}
  }
  // A responsive peer with a failed model load must not stall indefinitely.
  if(barrier_at&&now-barrier_at>60000)fail("native_barrier_timeout");
 }
 public:
 BattleSession(Network& network,Native& adapter,bool host,uint64_t nonce,
               std::array<uint8_t,32> digest,std::vector<uint64_t> ids,uint64_t now):
  net(network),native(adapter),host_(host),peers(std::move(ids)),last_rx(peers.size(),now),rng(uint32_t(nonce^(nonce>>32))){
  if(host_)party=std::make_unique<HostParty>(unsigned(peers.size()+1),nonce,digest);
  else client=std::make_unique<Session>(false,nonce,digest);
  // poll() may deliver Hello and the peer's Profile in the same tick. Reserve
  // the local account before receiving anything, rather than overwriting slot 0
  // after that first handshake has already populated the peer table.
  records[0]=native.account_record();records[0].steam=net.self;
  if(!nonce||peers.empty()||peers.size()>(host?2u:1u))failed_=true;
 }
 bool ready()const{return !failed_&&(host_?party->ready():client->ready);}
 bool failed()const{return failed_;}
 std::array<uint32_t,3> handshake_counts()const{return {hello_sent,hello_received,hello_mismatches};}
 const Session& state()const{return host_?party->guest(0):*client;}
 void fail(const char* reason,bool notify=true){
  if(failed_)return;failed_=true;
  // Best-effort Abort bypasses transmit so a failed send cannot recurse.
  if(notify)for(size_t i=0;i<peers.size();++i)net.send(peers[i],node(i).packet(Kind::Abort));
  if(party)party->fail();else{client->ready=false;client->phase=Phase::Failed;}
  native.halt(reason);
 }
 void tick(uint64_t now){
  if(failed_)return;
  if(now-hello_at>=1000){all(ready()?Kind::Heartbeat:Kind::Hello);hello_at=now;}
  if(failed_)return;
  net.poll(peers,[&](uint64_t sender,const Packet& p){if(!failed_)receive(sender,p,now);});
  if(failed_)return;
  if(ready()&&!announced&&(host_||activated_)){
   if(host_)all(Kind::Activate);
   if(failed_)return;
   announced=true;std::fill(last_rx.begin(),last_rx.end(),now);native.connected(host_,peers.size()+1);
   records_dirty=host_;
   if(!host_){auto p=node().packet(Kind::Profile);p.account=net.self;p.best=records[0].best;p.runs=records[0].runs;transmit(peers[0],p);}
  }
  if(announced)for(auto at:last_rx)if(now-at>15000){fail("peer_timeout");return;}
  if(!ready())return;
  metadata(now);
  if(failed_)return;
  auto& s=node();
  // Adapter must report the original game's committed party-failure event.
  // A zero gauge, one downed member, or a local respawn is NOT this event.
  if(host_&&s.phase!=Phase::Retrying&&native.party_failed()){
   if(!party->retry()){fail("retry_rejected");return;}
   all(Kind::Retry);if(failed_)return;reset_batch(now);retry_requested=false;rewarded_round=s.round;rewarded_kills=0;
  }
  if(host_&&profiles_ready()&&s.phase==Phase::Idle&&native.can_prepare()){
   auto ids=endless::draw(endless::preset(0),s.history,3,10,rng);
   if(ids.size()!=3||!party->offer({ids[0],ids[1],ids[2]})){fail("pool_rejected");return;}
   opening_motion=native.guardian_opening();
   reset_batch(now);all(Kind::Prepare);
   if(failed_)return;
  }
  barrier(now);if(failed_||s.phase!=Phase::Fighting)return;
  if(!start_applied){native.start(s.round,s.batch,host_);start_applied=true;barrier_at=0;}
  if(host_){
   auto ordinal=native.encounter();
   if(ordinal==s.encounter+1&&s.batch_kills+1==ordinal&&party->begin_encounter(ordinal))all(Kind::Encounter);
   if(failed_)return;
   if(s.encounter&&native.defeated(s.encounter)&&s.batch_kills+1==s.encounter){
    if(!party->kill()){fail("kill_rejected");return;}all(Kind::Kill);reward();
   }
  }else if(s.encounter>applied_encounter){
   // Loading barrier has completed before the host can authorize spawning.
   native.encounter_from_host(s.round,s.batch,s.encounter);applied_encounter=s.encounter;
  }
 }
};
}
