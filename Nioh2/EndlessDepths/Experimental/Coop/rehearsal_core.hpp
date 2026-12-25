#pragma once
#include "host_party.hpp"
#include <memory>
#include <random>
namespace endless::coop {
// Network rehearsal uses the real protocol/transport but never calls game APIs.
template<class Network> class BasicRehearsal {
 using Logger=void(*)(const char*,uint64_t,uint64_t,uint64_t);
 Network& transport;Logger log;std::unique_ptr<HostParty> party;std::unique_ptr<Session> client;
 uint64_t hello_at=0,step_at=0,waiting_at=0,send_error_at=0;std::vector<uint64_t> last_receive;
 std::mt19937 rng;bool announced=false;
 void send(uint64_t peer,const Packet& packet){
  if(!transport.send(peer,packet)&&hello_at!=send_error_at){log("packet_send_failed",unsigned(packet.kind),peer,0);send_error_at=hello_at;}
 }
 void send_all(Kind kind){for(size_t i=0;i<peers.size();++i)send(peers[i],node(i).packet(kind));}
 public:
 const bool host;const std::vector<uint64_t> peers;unsigned completed=0;bool failed=false,compatibility_mismatch=false;
 BasicRehearsal(Network& network,bool is_host,uint64_t nonce,std::array<uint8_t,32> digest,std::vector<uint64_t> ids,uint64_t now,Logger logger):
  transport(network),log(logger),last_receive(ids.size(),now),rng(uint32_t(nonce^(nonce>>32))),host(is_host),peers(std::move(ids)){
  if(host)party=std::make_unique<HostParty>(unsigned(peers.size()+1),nonce,digest);
  else client=std::make_unique<Session>(false,nonce,digest);
 }
 ~BasicRehearsal(){for(auto peer:peers)transport.close(peer);}
 Session& node(size_t i=0){return host?party->guest(i):*client;}
 bool ready()const{return !failed&&(host?party->ready():client->ready);}
 void tick(uint64_t now){
  if(failed)return;
  if(now-hello_at>=1000){send_all(ready()?Kind::Heartbeat:Kind::Hello);hello_at=now;}
  transport.poll(peers,[&](uint64_t sender,const Packet& packet){
   auto index=size_t(std::find(peers.begin(),peers.end(),sender)-peers.begin());auto& s=node(index);auto result=s.receive(packet);
   if(result==Result::Rejected){if(packet.compatibility!=s.compatibility)compatibility_mismatch=true;log(packet.compatibility!=s.compatibility?"compatibility_rejected":"packet_rejected",unsigned(packet.kind),packet.round,index);return;}
   last_receive[index]=now;log(result==Result::Duplicate?"packet_duplicate":"packet_received",unsigned(packet.kind),packet.round,index);
   if(packet.kind==Kind::Hello&&!announced)send(sender,s.packet(Kind::Hello));
   if(!host){
    if(packet.kind==Kind::Prepare)send(sender,s.packet(Kind::Prepared));
    if(packet.kind==Kind::Commit)send(sender,s.packet(Kind::Loaded));
    if(packet.kind==Kind::Retry)send(sender,s.packet(Kind::RetryReady));
    if(packet.kind==Kind::Kill&&result==Result::Accepted&&s.phase==Phase::Idle){++completed;log("rehearsal_group_complete",completed,s.round,s.kills);}
   }
  });
  if(ready()&&!announced){std::fill(last_receive.begin(),last_receive.end(),now);log("handshake_ready",peers.size()+1,host,0);announced=true;}
  // Native room membership does not imply the other diagnostic is running.
  // Keep polling and sending Hello until every current member has handshaken.
  if(!announced&&now-waiting_at>=15000){log("waiting_for_peer_start",peers.size(),0,0);waiting_at=now;}
  for(size_t i=0;i<last_receive.size();++i)if(announced&&now-last_receive[i]>15000){failed=true;if(party)party->fail();else{client->ready=false;client->phase=Phase::Failed;}log("peer_timeout",i,0,0);return;}
  if(!host||!ready()||now-step_at<1000||completed>=6)return;
  step_at=now;auto& s=node();
  if(party->phase()==Phase::Idle){
   if(completed==3&&s.round==1){if(party->retry())send_all(Kind::Retry);}
   else{auto ids=endless::draw(endless::preset(0),s.history,3,10,rng);if(ids.size()==3&&party->offer({ids[0],ids[1],ids[2]}))send_all(Kind::Prepare);}
  }else if(party->phase()==Phase::Preparing&&party->commit(true))send_all(Kind::Commit);
  else if(party->phase()==Phase::Loading&&party->start(true))send_all(Kind::Start);
  else if(party->phase()==Phase::Fighting){
   if(s.encounter==s.batch_kills&&party->begin_encounter(s.encounter+1))send_all(Kind::Encounter);
   else if(party->kill()){send_all(Kind::Kill);if(party->phase()==Phase::Idle){++completed;log("rehearsal_group_complete",completed,s.round,s.kills);}}
  }else if(party->phase()==Phase::Retrying&&party->finish_retry(true))log("rehearsal_retry_ready",s.round,0,0);
 }
};
}
