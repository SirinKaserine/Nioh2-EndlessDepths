#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "network_mode.hpp"
static unsigned checks=0;
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"FAIL %d: %s\n",__LINE__,#x);exit(1);}}while(0)
struct Memory {
 uintptr_t base=0x140000000,owner=0x200000000;
 int32_t state=0,role=0,world=0;uint8_t expedition=0;bool broken=false;unsigned reads=0;
 bool read(uintptr_t p,void* dst,size_t n){
  ++reads;if(broken)return false;
  if(p==base+0x1cef8f8&&n==4){memcpy(dst,&state,n);return true;}
  if(p==owner+0x1d40&&n==4){memcpy(dst,&role,n);return true;}
  if(p==owner+0x2040&&n==1){memcpy(dst,&expedition,n);return true;}
  if(p==owner+0x21b8&&n==4){memcpy(dst,&world,n);return true;}
  return false;
 }
 bool online(bool verified=false){reads=0;return endless::coop::network_context(base,owner,[&](uintptr_t p,void* v,size_t n){return read(p,v,n);},verified);}
};
int main(){
 using namespace endless::coop;Memory m;
 CHECK(!m.online()); // Native solo: no room or expedition.
 m.state=-1;CHECK(!m.online()); // Observed standalone native network state.
 m.state=14;
 // The exact failed fusion route: host role == 0 throughout online play.
 for(int world=0;world<=4;++world){
  m.expedition=world>=2;CHECK(m.role==0&&m.online());CHECK(m.reads==1);
  CHECK(!network_depth_enabled(true,false,134)); // Saved solo marker cannot bypass handshake.
  CHECK(arm_from_lobby(true,world)==(world==0));
 }
 CHECK(network_depth_enabled(true,true,134));
 CHECK(!network_depth_enabled(false,true,134));
 CHECK(!network_depth_enabled(true,true,135));
 CHECK(!network_depth_enabled(true,true,139)); // Never use a solo synthetic floor online.
 CHECK(!network_depth_enabled(true,true,144));
 CHECK(!arm_from_lobby(false,0));
 m.state=0;m.expedition=1;CHECK(m.online()); // Disconnect still in native expedition.
 m.expedition=0;m.role=1;CHECK(m.online()); // Visitor role also protects solo path.
 m.role=0;CHECK(!m.online());
 for(int state=6;state<=7;++state){
  m.state=state;m.world=0;CHECK(!m.online());CHECK(m.online(true));
  m.world=1;CHECK(!m.online(true)); // stale lobby proof alone cannot arm a mission
  m.role=1;CHECK(m.online());m.role=0;
 }
 m.state=-1;m.world=0;CHECK(!m.online(true));
 CHECK(release_native_after_halt(0,false,false,false));CHECK(release_native_after_halt(3,false,false,false));
 CHECK(release_native_after_halt(3,true,true,false));CHECK(release_native_after_halt(3,true,false,true));CHECK(!release_native_after_halt(3,true,false,false));
 m.broken=true;CHECK(m.online()); // Unreadable state must not restore a solo pool.
 printf("{\"checks\":%u,\"status\":\"passed\",\"regression\":\"role-zero expedition host must dispatch online\"}\n",checks);
}
