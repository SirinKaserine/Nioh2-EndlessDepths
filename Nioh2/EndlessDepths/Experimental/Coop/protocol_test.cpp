#include "protocol.hpp"
#include "native_scaling.hpp"
#include <cstdio>
#include <cstdlib>
#include <random>
using namespace endless::coop;
static unsigned checks=0;
#define CHECK(x) do{++checks;if(!(x)){std::fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#x);std::exit(1);}}while(0)
static Result deliver(Session& target,const Packet& packet){
 auto wire=encode(packet);Packet decoded;CHECK(decode(wire.data(),wire.size(),decoded));return target.receive(decoded);
}
static void connect(Session& host,Session& guest){
 CHECK(deliver(guest,host.packet(Kind::Hello))==Result::Accepted);
 CHECK(deliver(host,guest.packet(Kind::Hello))==Result::Accepted);
 CHECK(deliver(guest,host.packet(Kind::Hello))==Result::Accepted);
 CHECK(host.ready&&guest.ready);
}
static void prepare(Session& host,Session& guest,const std::array<uint32_t,3>& ids){
 CHECK(host.offer(ids));CHECK(!host.commit());
 auto p=host.packet(Kind::Prepare);
 CHECK(deliver(guest,p)==Result::Accepted);
 CHECK(deliver(guest,p)==Result::Duplicate);
 CHECK(deliver(host,guest.packet(Kind::Prepared))==Result::Accepted);
 CHECK(host.commit());CHECK(!host.start());
 CHECK(deliver(guest,host.packet(Kind::Commit))==Result::Accepted);
 CHECK(deliver(guest,host.packet(Kind::Commit))==Result::Duplicate);
 CHECK(deliver(host,guest.packet(Kind::Loaded))==Result::Accepted);
 CHECK(host.start());CHECK(deliver(guest,host.packet(Kind::Start))==Result::Accepted);
}
int main(){
 // The new account and clock fields must survive real wire encoding, including
 // 64-bit values that would be silently rounded through a floating-point path.
 for(unsigned kind=1;kind<=unsigned(Kind::RetryComplete);++kind){
  Packet p;p.kind=Kind(kind);p.host_nonce=0xfedcba9876543210ULL;p.guest_nonce=0xabcdef0123456789ULL;
  p.round=123;p.batch=456;p.ordinal=3;p.kills=789;p.bosses={1000017,1000018,1000020};
  for(size_t i=0;i<p.compatibility.size();++i)p.compatibility[i]=uint8_t(i*7);
  p.host=kind%2;p.account=0x0110000123456789ULL;p.stamp=0x123456789abcdef0ULL;
  p.best=0x87654321;p.runs=0x98765432;p.revision=0xa9876543;
  auto encoded=encode(p);Packet actual;CHECK(decode(encoded.data(),encoded.size(),actual));
  CHECK(actual.kind==p.kind&&actual.host_nonce==p.host_nonce&&actual.guest_nonce==p.guest_nonce);
  CHECK(actual.round==p.round&&actual.batch==p.batch&&actual.ordinal==p.ordinal&&actual.kills==p.kills);
  CHECK(actual.bosses==p.bosses&&actual.compatibility==p.compatibility&&actual.host==p.host);
  CHECK(actual.account==p.account&&actual.stamp==p.stamp&&actual.best==p.best&&actual.runs==p.runs&&actual.revision==p.revision);
 }
 CHECK(scaling_offset(false,1,false,true)==0x1a8);
 CHECK(scaling_offset(false,2,true,true)==0x1ae);
 CHECK(scaling_offset(true,1,false,false)==0x1c0);
 CHECK(scaling_offset(true,2,true,false)==0x1c6);
 CHECK(std::abs(scaling_factor(200,1.3f)-2.3f)<0.00001f);
 CHECK(std::abs(scaling_factor(300,1.3f)-3.6f)<0.00001f);
 CHECK(std::abs(scaling_factor(200,1.1f)-2.1f)<0.00001f);
 double target=0;CHECK(compensated_target(270000,2.3f,target));CHECK(std::abs(target-621000)<1);
 CHECK(!compensated_target(270000,NAN,target));CHECK(!compensated_target(270000,0,target));
 static_assert(endless::boss_count==61,"Update compatibility protocol when catalog changes");
 std::array<uint8_t,32> digest{};digest[0]=42;
 Session host(true,123,digest),guest(false,456,digest);connect(host,guest);
 auto bad=guest.packet(Kind::Hello);bad.compatibility[2]^=1;CHECK(deliver(host,bad)==Result::Rejected);
 bad=guest.packet(Kind::Hello);bad.guest_nonce=999;CHECK(deliver(host,bad)==Result::Rejected);
 CHECK(!host.offer({0,4321,377}));CHECK(!host.offer({4321,4321,377}));
 CHECK(!guest.offer({4321,377,1000001}));
 prepare(host,guest,{4321,377,1000001});
 CHECK(!host.kill());CHECK(!host.begin_encounter(2));CHECK(host.begin_encounter(1));
 CHECK(deliver(guest,host.packet(Kind::Encounter))==Result::Accepted);
 CHECK(deliver(guest,host.packet(Kind::Encounter))==Result::Duplicate);
 CHECK(host.kill());auto oldkill=host.packet(Kind::Kill);
 CHECK(deliver(guest,oldkill)==Result::Accepted);CHECK(deliver(guest,oldkill)==Result::Duplicate);
 CHECK(guest.kills==1);CHECK(!host.kill());
 CHECK(host.retry());auto retry=host.packet(Kind::Retry);CHECK(deliver(guest,retry)==Result::Accepted);
 CHECK(deliver(guest,retry)==Result::Duplicate);CHECK(deliver(guest,oldkill)==Result::Rejected);
 CHECK(!host.finish_retry());CHECK(deliver(host,guest.packet(Kind::RetryReady))==Result::Accepted);CHECK(host.finish_retry());
 CHECK(!host.offer({4321,5570,8995})); // Last actual appearance survives a wipe.
 CHECK(host.history==guest.history);
 auto pool=endless::preset(0);std::mt19937 rng(971);
 for(unsigned group=0;group<2000;++group){
  auto next=endless::draw(pool,host.history,3,10,rng);CHECK(next.size()==3);
  prepare(host,guest,{next[0],next[1],next[2]});
  for(unsigned slot=1;slot<=3;++slot){
   CHECK(host.begin_encounter(slot));CHECK(deliver(guest,host.packet(Kind::Encounter))==Result::Accepted);
   CHECK(host.kill());auto kill=host.packet(Kind::Kill);
   CHECK(deliver(guest,kill)==Result::Accepted);CHECK(deliver(guest,kill)==Result::Duplicate);
   CHECK(host.kills==guest.kills&&host.history==guest.history);
  }
  CHECK(host.phase==Phase::Idle&&guest.phase==Phase::Idle);
 }
 // Untrusted input cannot mutate decoder output when framing is invalid.
 Packet untouched;untouched.kills=777;auto wire=encode(oldkill);
 for(size_t length=0;length<wire.size();++length){CHECK(!decode(wire.data(),length,untouched));CHECK(untouched.kills==777);}
 wire[0]^=1;CHECK(!decode(wire.data(),wire.size(),untouched));CHECK(untouched.kills==777);
 std::array<uint8_t,wire_size+1> fuzz{};
 for(unsigned i=0;i<10000;++i){for(auto& b:fuzz)b=uint8_t(rng());CHECK(!decode(fuzz.data(),rng()%(fuzz.size()+1),untouched));}
 auto spoof=guest.packet(Kind::Heartbeat);spoof.host_nonce++;CHECK(deliver(host,spoof)==Result::Rejected);
 CHECK(deliver(guest,host.packet(Kind::Abort))==Result::Accepted);CHECK(!guest.ready);
 CHECK(deliver(guest,host.packet(Kind::Hello))==Result::Rejected);
 std::printf("{\"checks\":%u,\"groups\":2000,\"kills\":6000,\"status\":\"passed\"}\n",checks);
}
