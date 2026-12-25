#include "rehearsal_core.hpp"
#include <deque>
#include <map>
#include <cstdio>
#include <cstdlib>
using namespace endless::coop;
struct FakeNetwork {
 uint64_t self;bool online=true;
 static std::map<uint64_t,std::deque<std::pair<uint64_t,Packet>>> queues;
 bool send(uint64_t peer,const Packet& p){if(!online)return false;queues[peer].push_back({self,p});return true;}
 void close(uint64_t){}
 template<class F> void poll(const std::vector<uint64_t>& peers,F receive){
  if(!online)return;
  auto& q=queues[self];for(unsigned i=0;i<8&&!q.empty();++i){auto p=q.front();q.pop_front();if(std::find(peers.begin(),peers.end(),p.first)!=peers.end())receive(p.first,p.second);}
 }
};
std::map<uint64_t,std::deque<std::pair<uint64_t,Packet>>> FakeNetwork::queues;
static unsigned checks=0;
#define CHECK(x) do{++checks;if(!(x)){std::fprintf(stderr,"FAIL %d: %s\n",__LINE__,#x);std::exit(1);}}while(0)
static void logger(const char*,uint64_t,uint64_t,uint64_t){}
int main(){
 for(unsigned players:{2u,3u}){
  FakeNetwork::queues.clear();FakeNetwork hn{1},an{2},bn{3};std::array<uint8_t,32> digest{};
  BasicRehearsal<FakeNetwork> h(hn,true,100,digest,players==2?std::vector<uint64_t>{2}:std::vector<uint64_t>{2,3},0,logger);
  for(uint64_t t=100;t<=60000;t+=100){h.tick(t);CHECK(!h.failed);}
  BasicRehearsal<FakeNetwork> a(an,false,200,digest,{1},60000,logger);
  for(uint64_t t=60100;t<=90000;t+=100){h.tick(t);a.tick(t);CHECK(!h.failed);CHECK(!a.failed);}
  std::unique_ptr<BasicRehearsal<FakeNetwork>> b;
  if(players==3)b=std::make_unique<BasicRehearsal<FakeNetwork>>(bn,false,300,digest,std::vector<uint64_t>{1},90000,logger);
  for(uint64_t t=90100;t<=210000;t+=100){h.tick(t);a.tick(t);if(b)b->tick(t);}
  CHECK(h.ready());CHECK(a.ready());CHECK(h.completed==6);CHECK(a.completed==6);
  if(b){CHECK(b->ready());CHECK(b->completed==6);}
  an.online=false;if(b)bn.online=false;
  for(uint64_t t=210100;t<=226000;t+=100)h.tick(t);
  CHECK(h.failed);
 }
 std::printf("{\"checks\":%u,\"late_start_2_and_3_players\":true,\"post_handshake_timeout\":true}\n",checks);
}
