#include "battle_session.hpp"
#include "network_mode.hpp"
#include "room_control.hpp"
#include "../../Source/hud_counter_rules.hpp"
#include <map>
#include <deque>
#include <set>
#include <cstdio>
#include <cstdlib>
using namespace endless::coop;
static unsigned checks=0;
#define CHECK(x) do{++checks;if(!(x)){std::fprintf(stderr,"FAIL %d: %s\n",__LINE__,#x);std::exit(1);}}while(0)
struct Net {
 struct Message {uint64_t from,due;Packet packet;};
 uint64_t self;bool online=true;Kind fail_kind=Kind(0);unsigned failures=0,send_count=0;
 std::map<uint64_t,uint64_t> last_due;
 static uint64_t clock,delay;
 static std::map<uint64_t,std::deque<Message>> q;
 explicit Net(uint64_t id):self(id){}
 bool send(uint64_t to,const Packet& p){
  ++send_count;if(!online)return false;
  if(p.kind==fail_kind&&failures){--failures;return false;}
  // Reliable channel preserves per-sender order despite variable transit time.
  auto due=std::max(clock+delay+(delay?(send_count*17)%97:0),last_due[to]);last_due[to]=due;
  q[to].push_back({self,due,p});return true;
 }
 template<class F>void poll(const std::vector<uint64_t>& peers,F f){
  if(!online)return;for(int i=0;i<8&&!q[self].empty();++i){auto p=q[self].front();if(p.due>clock)break;q[self].pop_front();if(std::find(peers.begin(),peers.end(),p.from)!=peers.end())f(p.from,p.packet);}
 }
};
std::map<uint64_t,std::deque<Net::Message>> Net::q;
uint64_t Net::clock=0,Net::delay=0;
struct Native {
 bool allowed=false,load_done=false,failure=false,upstairs=false,halted=false;
 unsigned connections=0,loading=0,starts=0,retries=0,ordinal=0,dead=0,spawns=0,prepare_calls=0;
 std::array<uint32_t,3> bosses{};std::set<std::pair<uint32_t,uint32_t>> rewards;
 uint64_t account=0;unsigned completions=0;
 std::map<uint64_t,AccountRecord> profiles;
 endless::VisitCounter visit;
 AccountRecord account_record(){auto r=profiles[account];r.steam=account;return r;}
 void account_update(const AccountRecord& r){profiles[r.steam]=r;}
 void round_complete(uint32_t){++completions;}
 void latency(uint64_t,unsigned){}
 void send_failed(uint64_t){} void rejected(unsigned){} void connected(bool,unsigned){++connections;}
 bool can_prepare(){return allowed;}
 unsigned opening=0;unsigned guardian_opening(){return 177+unsigned(account%3);}
 bool prepare(uint32_t,uint32_t,const std::array<uint32_t,3>& ids,unsigned motion){opening=motion;visit.set_inside(true);bosses=ids;++prepare_calls;return true;}
 void load(uint32_t,uint32_t){++loading;}
 bool loaded(uint32_t,uint32_t){return load_done;}
 void start(uint32_t,uint32_t,bool){++starts;allowed=false;ordinal=dead=0;}
 unsigned encounter(){return ordinal;}
 bool defeated(unsigned n){return dead==n;}
 void encounter_from_host(uint32_t,uint32_t,unsigned){++spawns;}
 void reward_local(uint32_t round,uint32_t kills){CHECK(rewards.emplace(round,kills).second);CHECK(visit.confirm(round,kills));}
 bool party_failed(){return failure;}
 void retry(uint32_t){++retries;failure=false;}
 bool in_preparation(uint32_t){return upstairs;}
 void halt(const char*){halted=true;}
};
int main(){
 // Replay the asymmetric pre-departure state from the paired beta.6 logs.
 // The host is in state 14, the guest in state 7, both role/expedition zero.
 {
  Net::q.clear();Net hn{1},an{2};Native h,a;h.account=1;a.account=2;
  std::array<uint8_t,32> hash{};
  BattleSession<Net,Native> host(hn,h,true,101,hash,{2},0),guest(an,a,false,202,hash,{1},0);
  auto lobby_online=[](int state,const RoomView& observed){
   constexpr uintptr_t base=0x140000000,owner=0x200000000;
   return network_context(base,owner,[&](uintptr_t address,void* value,size_t bytes){
    const int result=address==base+0x1cef8f8?state:0;std::memcpy(value,&result,bytes);return true;
   },observed.known&&observed.lobby&&observed.roster.size()>=2);
  };
  const auto verified=room_view(800,1,2,{2,1});
  CHECK(!lobby_online(7,{}));CHECK(!lobby_online(7,room_view(800,2,2,{2})));CHECK(lobby_online(7,verified));
  for(uint64_t now=100;now<=4000;now+=100){
   if(lobby_online(14,verified))host.tick(now);
   if(lobby_online(7,verified))guest.tick(now);
  }
  CHECK(h.connections==1&&a.connections==1);
  const auto hc=host.handshake_counts(),ac=guest.handshake_counts();
  CHECK(hc[0]&&hc[1]&&!hc[2]&&ac[0]&&ac[1]&&!ac[2]);
  CHECK(h.prepare_calls==0&&a.prepare_calls==0);
  // Paired beta.7 capture: the guest's mode went offline for 16 ms
  // between the verified lobby and the dock. Keep the same bound session.
  DepartureHandoff handoff;
  auto departure=[&](bool online,uint64_t now){
   auto route=handoff.update(online,a.connections&&!a.halted,now);
   if(route==DepartureHandoff::Route::Offline)guest.fail("coop_returned_offline");
   if(route==DepartureHandoff::Route::Online)guest.tick(now);
   host.tick(now);
   return route;
  };
  CHECK(departure(false,4016)==DepartureHandoff::Route::Waiting);
  CHECK(!host.failed()&&!guest.failed()&&!a.prepare_calls&&!h.prepare_calls);
  CHECK(departure(true,4032)==DepartureHandoff::Route::Online);
  CHECK(a.connections==1&&h.connections==1&&!host.failed()&&!guest.failed());
  h.allowed=true;h.load_done=a.load_done=true;
  for(uint64_t now=4100;now<=6000;now+=100)departure(true,now);
  CHECK(h.starts==1&&a.starts==1&&h.bosses==a.bosses);CHECK(h.opening==178&&a.opening==178);CHECK(endless::preset(0).size()==61);
  CHECK(departure(false,6100)==DepartureHandoff::Route::Waiting);
  CHECK(departure(false,8099)==DepartureHandoff::Route::Waiting);
  CHECK(departure(false,8100)==DepartureHandoff::Route::Offline);
  CHECK(host.failed()&&guest.failed()&&h.rewards.empty()&&a.rewards.empty());
  CHECK(handoff.update(false,false,8200)==DepartureHandoff::Route::Offline);
 }
 // A modded guest must not activate while a third, unmodded player is present.
 {
  Net::q.clear();Net hn{1},an{2},bn{3};Native h,a,b;h.account=1;a.account=2;b.account=3;
  std::array<uint8_t,32> hash{};
  BattleSession<Net,Native> host(hn,h,true,100,hash,{2,3},0),guest(an,a,false,200,hash,{1},0);
  for(uint64_t now=100;now<=20000;now+=100){host.tick(now);guest.tick(now);}
  CHECK(guest.ready());CHECK(!host.ready());CHECK(h.connections==0&&a.connections==0);
  CHECK(h.prepare_calls==0&&a.prepare_calls==0);
  // A late matching third peer releases the all-party activation barrier.
  BattleSession<Net,Native> third(bn,b,false,300,hash,{1},20000);
  for(uint64_t now=20100;now<=25000;now+=100){host.tick(now);guest.tick(now);third.tick(now);}
  CHECK(h.connections==1&&a.connections==1&&b.connections==1);
  CHECK(!host.failed()&&!guest.failed()&&!third.failed());
 }
 // A different runtime digest is an ordinary non-mod-compatible room.
 {
  Net::q.clear();Net hn{1},an{2};Native h,a;h.account=1;a.account=2;
  std::array<uint8_t,32> hash{},wrong{};wrong[0]=1;
  BattleSession<Net,Native> host(hn,h,true,100,hash,{2},0),guest(an,a,false,200,wrong,{1},0);
  for(uint64_t now=100;now<=5000;now+=100){host.tick(now);guest.tick(now);}
  CHECK(!host.ready()&&!guest.ready());CHECK(h.connections==0&&a.connections==0);
  CHECK(host.handshake_counts()[2]&&guest.handshake_counts()[2]);
 }

 for(unsigned players:{2u,3u}){
  Net::q.clear();Net hn{1},an{2},bn{3};Native h,a,b;std::array<uint8_t,32> hash{};
  h.account=1;a.account=2;b.account=3;
  h.profiles[1]={1,8,2};a.profiles[2]={2,1,4};b.profiles[3]={3,9,7};
  BattleSession<Net,Native> host(hn,h,true,100,hash,players==2?std::vector<uint64_t>{2}:std::vector<uint64_t>{2,3},0);
  BattleSession<Net,Native> guest(an,a,false,200,hash,{1},0);
  std::unique_ptr<BattleSession<Net,Native>> third;if(players==3)third=std::make_unique<BattleSession<Net,Native>>(bn,b,false,300,hash,std::vector<uint64_t>{1},0);
  uint64_t now=0;
  auto ticks=[&](unsigned count){for(unsigned i=0;i<count;++i){now+=100;host.tick(now);guest.tick(now);if(third)third->tick(now);}};
  ticks(300);CHECK(host.ready());CHECK(guest.ready());CHECK(h.starts==0);CHECK(h.rewards.empty());
  CHECK(h.profiles[2].best==1&&a.profiles[1].best==8);CHECK(h.profiles[1].runs==2);
  auto forged=guest.state().packet(Kind::Profile);forged.account=1;forged.best=999;forged.runs=999;an.send(1,forged);ticks(2);CHECK(h.profiles[1].best==8);
  h.allowed=true;ticks(10);CHECK(h.loading==1&&a.loading==1);CHECK(h.starts==0);
  h.load_done=a.load_done=true;if(players==3){ticks(10);CHECK(h.starts==0);b.load_done=true;}
  ticks(10);CHECK(h.starts==1&&a.starts==1);CHECK(h.bosses==a.bosses);CHECK(h.prepare_calls==1);
  ticks(200);CHECK(h.rewards.empty()&&a.rewards.empty()); // Time does not fabricate kills.
  for(unsigned i=1;i<=3;++i){h.ordinal=i;ticks(2);CHECK(a.spawns==i);h.dead=i;ticks(2);CHECK(h.rewards.size()==i&&a.rewards.size()==i);}
  CHECK(host.state().phase==Phase::Idle);CHECK(guest.state().phase==Phase::Idle);
  CHECK(h.profiles[2].best==3&&a.profiles[2].best==3&&h.profiles[1].best==8);
  if(third)CHECK(b.profiles[2].best==3&&b.profiles[3].best==9);
  auto stale=guest.state().packet(Kind::Profile);stale.account=2;stale.best=1;stale.runs=0;
  an.send(1,stale);ticks(2);CHECK(h.profiles[2].best==3&&h.profiles[2].runs==4);
  auto duplicate=host.state().packet(Kind::Kill);hn.send(2,duplicate);ticks(2);CHECK(a.rewards.size()==3);
  CHECK(h.visit.total==3&&a.visit.total==3);if(third)CHECK(b.visit.total==3);
  h.failure=true;ticks(10);CHECK(h.retries==1&&a.retries==1);CHECK(host.state().phase==Phase::Retrying);
  h.upstairs=a.upstairs=true;if(players==3){ticks(10);CHECK(host.state().phase==Phase::Retrying);b.upstairs=true;}
  ticks(10);CHECK(host.state().phase==Phase::Idle);CHECK(host.state().round==2);CHECK(host.state().history.size()==3);
  CHECK(guest.state().phase==Phase::Idle);CHECK(h.completions==1);
  CHECK(h.visit.total==3&&a.visit.total==3);if(third)CHECK(b.visit.total==3);
  CHECK(h.profiles[1].runs==3&&a.profiles[1].runs==3&&a.profiles[2].runs==5);
  if(third){CHECK(b.profiles[1].runs==3&&b.profiles[2].runs==5&&b.profiles[3].runs==8);}
  auto completed=host.state().packet(Kind::RetryComplete);hn.send(2,completed);ticks(2);CHECK(a.profiles[2].runs==5);
  h.allowed=true;ticks(10);CHECK(h.starts==2&&a.starts==2);
  h.ordinal=1;h.dead=1;ticks(3);CHECK(h.rewards.size()==4&&a.rewards.size()==4);
  CHECK(h.visit.total==4&&a.visit.total==4);if(third)CHECK(b.visit.total==4);
  CHECK(h.profiles[2].best==3&&a.profiles[2].best==3);
  // Disconnect during the return barrier is not a completed run, even when
  // the host has already reached preparation and waits for the other player.
  h.upstairs=a.upstairs=b.upstairs=false;h.failure=true;ticks(10);h.upstairs=true;ticks(2);
  CHECK(host.state().phase==Phase::Retrying&&h.profiles[1].runs==3);
  an.online=false;if(third)bn.online=false;for(unsigned i=0;i<170;++i){now+=100;host.tick(now);}CHECK(host.failed()&&h.halted);
  CHECK(h.profiles[1].runs==3);
 }
 CHECK(!refill_allowed(quick_change_scroll));CHECK(refill_allowed(35156));
 CHECK(gauge_reward(0,300000)==60000);CHECK(gauge_reward(290000,300000)==10000);
 CHECK(gauge_reward(300000,300000)==0);CHECK(gauge_reward(-1,300000)==0);
 CHECK(return_item_blocked(0xcbef,true,true));CHECK(return_item_blocked(0xb70a,true,false));
 CHECK(!return_item_blocked(0xb70a,true,true));CHECK(!return_item_blocked(0xb70a,false,false));
 CHECK(!return_item_blocked(0xb70a,true,false,true));CHECK(!return_item_blocked(0x1817,true,false,true));
 CHECK(return_item_blocked(0xcbef,true,false,true));CHECK(return_item_blocked(0xf774,true,false,true));
 // Every one-shot transition must stop on a failed reliable enqueue instead
 // of continuing locally while its peer waits forever for that transition.
 for(auto kind:{Kind::Activate,Kind::Prepare,Kind::Commit,Kind::Start,Kind::Encounter,Kind::Kill,Kind::Retry,Kind::RetryComplete,Kind::Prepared,Kind::Loaded,Kind::RetryReady}){
  Net::q.clear();Net hn{1},an{2};Native h,a;h.account=1;a.account=2;
  std::array<uint8_t,32> hash{};
  BattleSession<Net,Native> host(hn,h,true,100,hash,{2},0),guest(an,a,false,200,hash,{1},0);
  bool guest_fault=kind==Kind::Prepared||kind==Kind::Loaded||kind==Kind::RetryReady;
  auto& broken=guest_fault?an:hn;broken.fail_kind=kind;broken.failures=1;
  h.allowed=true;h.load_done=a.load_done=true;
  for(uint64_t now=100;now<10000&&(!host.failed()||!guest.failed());now+=100){
   if(h.starts){h.ordinal=1;if(kind==Kind::Kill)h.dead=1;}
   if(h.starts&&(kind==Kind::Retry||kind==Kind::RetryComplete||kind==Kind::RetryReady)){h.failure=true;h.upstairs=a.upstairs=true;}
   host.tick(now);guest.tick(now);
  }
  CHECK(broken.failures==0);CHECK(host.failed()&&guest.failed());CHECK(h.halted&&a.halted);
  auto starts=h.starts+a.starts;auto rewards=h.rewards.size()+a.rewards.size();
  for(uint64_t now=10000;now<20000;now+=100){host.tick(now);guest.tick(now);}
  CHECK(starts==h.starts+a.starts);CHECK(rewards==h.rewards.size()+a.rewards.size());
  if(kind==Kind::Activate)CHECK(h.connections==0&&a.connections==0);
 }
 // A failed metadata send must retry at a bounded rate without stopping play.
 {
  Net::q.clear();Net hn{1},an{2};Native h,a;h.account=1;a.account=2;h.profiles[1]={1,19,6};
  std::array<uint8_t,32> hash{};
  BattleSession<Net,Native> host(hn,h,true,100,hash,{2},0),guest(an,a,false,200,hash,{1},0);
  hn.fail_kind=Kind::Profile;hn.failures=4;
  for(uint64_t now=100;now<=10000;now+=100){host.tick(now);guest.tick(now);}
  CHECK(!host.failed()&&!guest.failed());CHECK(a.profiles[1].best==19&&a.profiles[1].runs==6);
  CHECK(hn.send_count<100);CHECK(hn.failures==0);
  hn.fail_kind=Kind::Abort;hn.failures=1;host.fail("test_abort_enqueue_failure");CHECK(host.failed()&&h.halted);CHECK(hn.failures==0);
 }
 // Ordered latency, jitter and repeated controls: compare all endpoints after
 // each kill, across groups and a full native failure/retry, not just a digest.
 for(unsigned players:{2u,3u})for(uint64_t latency:{40u,250u,800u}){
  Net::q.clear();Net::clock=0;Net::delay=latency;Net hn{1},an{2},bn{3};Native h,a,b;
  h.account=1;a.account=2;b.account=3;h.load_done=a.load_done=b.load_done=true;
  std::array<uint8_t,32> hash{};
  BattleSession<Net,Native> host(hn,h,true,100,hash,players==2?std::vector<uint64_t>{2}:std::vector<uint64_t>{2,3},0),guest(an,a,false,200,hash,{1},0);
  std::unique_ptr<BattleSession<Net,Native>> third;if(players==3)third=std::make_unique<BattleSession<Net,Native>>(bn,b,false,300,hash,std::vector<uint64_t>{1},0);
  uint64_t now=0;
  auto step=[&](){now+=16;Net::clock=now;host.tick(now);guest.tick(now);if(third)third->tick(now);};
  auto until=[&](auto predicate){auto deadline=now+14000;while(!predicate()&&now<deadline)step();CHECK(predicate());CHECK(!host.failed()&&!guest.failed());if(third)CHECK(!third->failed());};
  until([&](){return h.connections&&a.connections&&(!third||b.connections);});
  std::vector<uint32_t> recent;
  for(unsigned batch=1;batch<=5;++batch){
   h.allowed=true;until([&](){return h.starts==batch&&a.starts==batch&&(!third||b.starts==batch);});
   CHECK(h.bosses==a.bosses);if(third)CHECK(h.bosses==b.bosses);
   for(unsigned ordinal=1;ordinal<=3;++ordinal){
    auto id=h.bosses[ordinal-1];CHECK(std::find(recent.begin(),recent.end(),id)==recent.end());endless::remember(recent,id,10);
    h.ordinal=ordinal;auto count=(batch-1)*3+ordinal;
    until([&](){return a.spawns==count&&(!third||b.spawns==count);});
    h.dead=ordinal;step();CHECK(h.rewards.size()==count);CHECK(h.profiles[1].best==count);
    auto duplicate=host.state().packet(Kind::Kill);hn.send(2,duplicate);if(third)hn.send(3,duplicate);
    until([&](){return a.rewards.size()==count&&(!third||b.rewards.size()==count);});
    CHECK(h.visit.total==count&&a.visit.total==count);if(third)CHECK(b.visit.total==count);
   }
  }
  until([&](){return a.profiles[1].best==15&&a.profiles[2].best==15&&(!third||b.profiles[3].best==15);});
  h.failure=true;until([&](){return h.retries==1&&a.retries==1&&(!third||b.retries==1);});
  h.upstairs=a.upstairs=true;for(int i=0;i<160;++i)step();if(third){CHECK(h.completions==0);b.upstairs=true;}
  until([&](){return h.completions==1&&guest.state().phase==Phase::Idle&&a.profiles[2].runs==1&&(!third||b.profiles[3].runs==1);});
  CHECK(h.visit.total==15&&a.visit.total==15);CHECK(host.state().round==2&&host.state().kills==0);
 }
 Net::clock=Net::delay=0;
 std::printf("{\"checks\":%u,\"status\":\"passed\",\"native_event_driven\":true,\"party_sizes\":[2,3]}\n",checks);
}
