#include "host_party.hpp"
#include <cstdio>
#include <cstdlib>
using namespace endless::coop;
static unsigned checks=0;
#define CHECK(x) do{++checks;if(!(x)){std::fprintf(stderr,"FAIL %d: %s\n",__LINE__,#x);std::exit(1);}}while(0)
static void handshake(Session& host,Session& guest){
 CHECK(guest.receive(host.packet(Kind::Hello))==Result::Accepted);
 CHECK(host.receive(guest.packet(Kind::Hello))==Result::Accepted);
 CHECK(guest.receive(host.packet(Kind::Hello))==Result::Accepted);
}
int main(){
 std::array<uint8_t,32> digest{};digest[0]=77;
 HostParty invalid(4,100,digest);CHECK(!invalid.ready());CHECK(!invalid.offer({4321,377,1000001}));
 for(unsigned players:{2u,3u}){
  HostParty host(players,100,digest);std::vector<Session> guests;
  for(unsigned i=1;i<players;++i)guests.emplace_back(false,200+i,digest);
  for(size_t i=0;i<guests.size();++i)handshake(host.guest(i),guests[i]);
  CHECK(host.ready()&&host.aligned());CHECK(host.offer({4321,377,1000001}));
  for(size_t i=0;i<guests.size();++i){
   CHECK(!host.commit(true));CHECK(guests[i].receive(host.guest(i).packet(Kind::Prepare))==Result::Accepted);
   CHECK(host.guest(i).receive(guests[i].packet(Kind::Prepared))==Result::Accepted);
  }
  CHECK(!host.commit(false));CHECK(host.commit(true));
  for(size_t i=0;i<guests.size();++i){
   CHECK(!host.start(true));CHECK(guests[i].receive(host.guest(i).packet(Kind::Commit))==Result::Accepted);
   CHECK(host.guest(i).receive(guests[i].packet(Kind::Loaded))==Result::Accepted);
  }
  CHECK(!host.start(false));CHECK(host.start(true));
  for(size_t i=0;i<guests.size();++i)CHECK(guests[i].receive(host.guest(i).packet(Kind::Start))==Result::Accepted);
  for(unsigned slot=1;slot<=3;++slot){
   CHECK(host.begin_encounter(slot));
   for(size_t i=0;i<guests.size();++i)CHECK(guests[i].receive(host.guest(i).packet(Kind::Encounter))==Result::Accepted);
   CHECK(host.kill());
   for(size_t i=0;i<guests.size();++i){
    CHECK(guests[i].receive(host.guest(i).packet(Kind::Kill))==Result::Accepted);
    CHECK(guests[i].receive(host.guest(i).packet(Kind::Kill))==Result::Duplicate);
    CHECK(guests[i].kills==slot);
   }
  }
  CHECK(host.retry());
  for(size_t i=0;i<guests.size();++i){
   CHECK(!host.finish_retry(true));CHECK(guests[i].receive(host.guest(i).packet(Kind::Retry))==Result::Accepted);
   CHECK(host.guest(i).receive(guests[i].packet(Kind::RetryReady))==Result::Accepted);
  }
  CHECK(!host.finish_retry(false));CHECK(host.finish_retry(true));CHECK(host.guest(0).kills==0);
  CHECK(host.guest(0).history.size()==3); // Wipe does not allow immediate repeats.
  // A peer with a lost or mismatched session blocks all further transitions.
  host.guest(0).ready=false;CHECK(!host.offer({5570,8995,1580}));CHECK(!host.start(true));
  host.fail();CHECK(host.phase()==Phase::Failed);
 }
 std::printf("{\"checks\":%u,\"party_sizes\":[2,3],\"status\":\"passed\"}\n",checks);
}
