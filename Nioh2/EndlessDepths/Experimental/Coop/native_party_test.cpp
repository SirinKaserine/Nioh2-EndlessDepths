#include "native_party.hpp"
#include <map>
#include <cstdio>
#include <cstdlib>
using namespace endless::coop;
static unsigned checks=0;
#define CHECK(x) do{++checks;if(!(x)){std::fprintf(stderr,"FAIL %d: %s\n",__LINE__,#x);std::exit(1);}}while(0)
struct Memory {
 uintptr_t base=0x140000000ull,backend=0x2000000000ull,room=0x2000010000ull,identity=0x2000020000ull,rows=0x2000030000ull;
 std::map<uintptr_t,std::vector<uint8_t>> blocks;bool change_during_read=false;
 uint64_t self=0x0110000100000003ull,friend1=0x0110000100000001ull,friend2=0x0110000100000002ull,lobby=0x0186000000000123ull;
 void block(uintptr_t address,size_t size){blocks[address]=std::vector<uint8_t>(size);}
 template<class T>void put(uintptr_t address,T value){auto it=blocks.upper_bound(address);CHECK(it!=blocks.begin());--it;CHECK(address-it->first+sizeof(T)<=it->second.size());std::memcpy(it->second.data()+address-it->first,&value,sizeof(T));}
 bool read(uintptr_t address,void* data,size_t size){
  auto it=blocks.upper_bound(address);if(it==blocks.begin())return false;--it;
  if(address-it->first>it->second.size()||size>it->second.size()-(address-it->first))return false;
  std::memcpy(data,it->second.data()+address-it->first,size);
  if(change_during_read&&address==rows)put<int32_t>(base+0x1cef8f8,-1);
  return true;
 }
 Memory(){
  block(base+0x1cef8f8,4);put<int32_t>(base+0x1cef8f8,14);
  block(base+0x1cef902,1);put<uint8_t>(base+0x1cef902,0);
  for(unsigned i=0;i<4;++i){block(base+0x1ceed4c+i*0x39c,1);put<uint8_t>(base+0x1ceed4c+i*0x39c,i<2?1:0);}
  block(base+0x3328370,8);put<uintptr_t>(base+0x3328370,backend);
  block(backend,0x280);block(room,0x30);block(identity,0x18);block(rows,4*0xa8);
  put<uintptr_t>(backend+0x190,room);put<uintptr_t>(room+0x18,identity);put<uint64_t>(identity+8,lobby);
  put<int32_t>(backend+0x198,4);put<uintptr_t>(backend+0x1a0,rows);put<int32_t>(backend+0x1b0,0);
  for(unsigned i=0;i<4;++i)put<int32_t>(rows+i*0xa8+0x94,-1);
  peer(0,self,0);peer(1,friend1,1);
 }
 void peer(unsigned index,uint64_t id,int slot){put<uint64_t>(rows+index*0xa8+8,id);put<int32_t>(rows+index*0xa8+0x94,slot);put<uint32_t>(rows+index*0xa8+0xa0,3);}
 NativeParty snapshot(){return read_native_party(base,[&](uintptr_t a,void* data,size_t size){return read(a,data,size);});}
};
int main(){
 Memory m;auto p=m.snapshot();
 Memory lobby_only;lobby_only.put<int32_t>(lobby_only.base+0x1cef8f8,7);lobby_only.put<uint8_t>(lobby_only.base+0x1cef902,0xff);
 auto read=[&](uintptr_t a,void* v,size_t n){return lobby_only.read(a,v,n);};
 CHECK(lobby_only.snapshot().active_players==0);CHECK(read_lobby_identity(lobby_only.base,read)==lobby_only.lobby);
 unsigned identity_reads=0;
 CHECK(read_lobby_identity(lobby_only.base,[&](uintptr_t a,void* v,size_t n){if(a==lobby_only.identity+8&&++identity_reads==2)return false;return read(a,v,n);})==0);
 CHECK(p.active_players==2&&p.table_readable&&p.stable);CHECK(p.lobby==m.lobby);CHECK(p.host==m.self);
 CHECK(native_partners(p,m.self,true)==std::vector<uint64_t>{m.friend1});CHECK(native_partners(p,m.friend1,false)==std::vector<uint64_t>{m.self});
 CHECK(native_partners(p,m.self,false).empty());
 m.put<uint8_t>(m.base+0x1ceed4c,0);p=m.snapshot();CHECK(p.active_players==2);CHECK(native_partners(p,m.self,true).size()==1);
 m.put<uint8_t>(m.base+0x1ceed4c,1);
 // Regression: the obsolete pending-query field is zero, but the real lobby works.
 CHECK(m.read(m.backend+0x260,&p.lobby,8));CHECK(p.lobby==0);CHECK(m.snapshot().lobby==m.lobby);
 // Native party remains discoverable if the Steam lobby is no longer retained.
 m.put<uintptr_t>(m.backend+0x190,0);p=m.snapshot();CHECK(p.lobby==0&&p.active_players==2);CHECK(native_partners(p,m.self,true).size()==1);
 // Three-player table, arbitrary host row and local physical player index.
 m.peer(2,m.friend2,2);m.put<uint8_t>(m.base+0x1ceed4c+2*0x39c,1);m.put<int32_t>(m.backend+0x1b0,1);m.put<uint8_t>(m.base+0x1cef902,2);
 p=m.snapshot();CHECK(p.active_players==3&&p.host==m.friend1&&p.local_slot==2);
 CHECK(native_partners(p,m.friend1,true).size()==2);CHECK(native_partners(p,m.self,false)==std::vector<uint64_t>{m.friend1});
 // Stale identities must never produce a party while offline.
 m.put<int32_t>(m.base+0x1cef8f8,-1);p=m.snapshot();CHECK(p.active_players==0);CHECK(native_partners(p,m.self,false).empty());
 Memory duplicate;duplicate.peer(1,duplicate.self,1);p=duplicate.snapshot();CHECK(!p.table_readable&&native_partners(p,duplicate.self,true).empty());
 Memory incomplete;incomplete.put<uint32_t>(incomplete.rows+0xa8+0xa0,1);p=incomplete.snapshot();CHECK(p.active_players==2&&p.peers.size()==1);CHECK(native_partners(p,incomplete.self,true).empty());
 Memory changing;changing.change_during_read=true;p=changing.snapshot();CHECK(!p.stable&&p.peers.empty());
 Memory corrupt;corrupt.put<int32_t>(corrupt.backend+0x198,0x7fffffff);p=corrupt.snapshot();CHECK(!p.table_readable);CHECK(p.active_players==2);
 CHECK(!individual_steam_id(0));CHECK(!individual_steam_id(m.lobby));CHECK(lobby_steam_id(m.lobby));
 std::printf("{\"checks\":%u,\"status\":\"passed\",\"regression\":\"zero pending lobby is not zero party size\"}\n",checks);
}
