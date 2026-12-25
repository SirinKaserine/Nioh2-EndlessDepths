
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <map>
#include <array>
#include "../../Source/boss_catalog.hpp"
#include "../../Source/overlay_poll.hpp"
#include "network_mode.hpp"
#define FALSE false
static unsigned checks=0,reads=0,mode_queries=0,calls=0,native_calls=0,restore_calls=0,hide_calls=0;
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"FAIL %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static std::map<uintptr_t,std::array<unsigned char,8>> memory;
template<class T> T peek(uintptr_t p){T v{};auto it=memory.find(p);if(it!=memory.end())memcpy(&v,it->second.data(),sizeof v);return v;}
template<class T> T get(uintptr_t p){++reads;return peek<T>(p);}
template<class T> void put(uintptr_t p,T v){std::array<unsigned char,8> a{};memcpy(a.data(),&v,sizeof v);memory[p]=a;}
static bool entry_active=true,stop_requested=false,valid_floor=true,online=false,helper_ready=true;
static uintptr_t base=0,owned=0x200000;
static uintptr_t owner(){return owned;}
static bool valid(uintptr_t){return entry_active&&valid_floor;}
static bool coop_online(){++mode_queries;return endless::coop::network_context(base,owned,[](uintptr_t p,void* v,size_t n){++reads;if(p==base+0x1cef8f8){int state=online?14:-1;memcpy(v,&state,n);}else memset(v,0,n);return true;});}
static void event(const char*,int64_t=0,int64_t=0,int64_t=0){}
struct DojoRecoveryActor{uintptr_t actor=0,row=0;int entity=0;};
static DojoRecoveryActor dojo_recovery_actors[3]{};
static float seen_limit=0;
static void original_dojo_ki_update(uintptr_t ki,float){++native_calls;seen_limit=peek<float>(ki+0x34);}
using HANDLE=uintptr_t;
static HANDLE label_ready=1;
constexpr unsigned SYNCHRONIZE=1,WAIT_OBJECT_0=0;
static HANDLE OpenEventW(unsigned,bool,const wchar_t*){return 1;}
static unsigned WaitForSingleObject(HANDLE,unsigned){return helper_ready?0:1;}
static unsigned long GetCurrentProcessId(){return 1;}
static long InterlockedExchange(long* p,long v){auto old=*p;*p=v;return old;}
struct Label{long visible=0;wchar_t text[64]{};};
static Label label;static Label* label_state=&label;
static uintptr_t hidden_name_layout=0;
static uint32_t last_written[3]{};
static std::array<endless::Alias,3> boss_aliases{};
static bool layout_call(uintptr_t,int,bool){++hide_calls;return true;}
static void restore_boss_name(){++restore_calls;hidden_name_layout=0;label.visible=0;}
static void __fastcall old_ki(uintptr_t ki,float dt){
if(coop_online()){original_dojo_ki_update(ki,dt);return;}

 ++calls;bool adjusted=false;float saved_limit=0;
 if(entry_active&&!stop_requested&&
    (dojo_recovery_actors[0].actor||dojo_recovery_actors[1].actor||dojo_recovery_actors[2].actor)){
  auto actor=get<uintptr_t>(ki);
  for(const auto& candidate:dojo_recovery_actors)if(actor&&candidate.actor==actor){
   if(valid(owner()+0x3470)&&get<int>(owner()+0x21b8)==3&&
      get<uintptr_t>(actor+0x1688)==candidate.row&&get<int>(actor)==candidate.entity&&
      get<uintptr_t>(actor+0x270)+0x40==ki&&get<int>(ki-0x30)!=1){
    float base_rate=get<float>(ki+0x28),limit=get<float>(ki+0x34);
    float realm_rate=base_rate*0.5f;
    // Native recovery limits take the lower rate. Keep stronger slow effects,
    // and do not halve the rate again when a real Dark Realm supplies its cap.
    if(base_rate>0&&(limit<0||limit>realm_rate)){
     saved_limit=limit;put<float>(ki+0x34,realm_rate);adjusted=true;
    }
   }
   break;
  }
 }
 original_dojo_ki_update(ki,dt);
 // The cap belongs to this update only; never leave a modifier on a recycled
// actor, a player, or an actor leaving the custom session.
 if(adjusted)put<float>(ki+0x34,saved_limit);
 --calls;
}
static void __fastcall new_ki(uintptr_t ki,float dt){
 ++calls;bool adjusted=false;float saved_limit=0;
 if(entry_active&&!stop_requested&&
    (dojo_recovery_actors[0].actor||dojo_recovery_actors[1].actor||dojo_recovery_actors[2].actor)){
  auto actor=get<uintptr_t>(ki);
  for(const auto& candidate:dojo_recovery_actors)if(actor&&candidate.actor==actor){
   if(!coop_online()&&valid(owner()+0x3470)&&get<int>(owner()+0x21b8)==3&&
      get<uintptr_t>(actor+0x1688)==candidate.row&&get<int>(actor)==candidate.entity&&
      get<uintptr_t>(actor+0x270)+0x40==ki&&get<int>(ki-0x30)!=1){
    float base_rate=get<float>(ki+0x28),limit=get<float>(ki+0x34);
    float realm_rate=base_rate*0.5f;
    // Native recovery limits take the lower rate. Keep stronger slow effects,
    // and do not halve the rate again when a real Dark Realm supplies its cap.
    if(base_rate>0&&(limit<0||limit>realm_rate)){
     saved_limit=limit;put<float>(ki+0x34,realm_rate);adjusted=true;
    }
   }
   break;
  }
 }
 original_dojo_ki_update(ki,dt);
 // The cap belongs to this update only; never leave a modifier on a recycled
// actor, a player, or an actor leaving the custom session.
 if(adjusted)put<float>(ki+0x34,saved_limit);
 --calls;
}
static void old_name(){
 if(!label_state)return;
 if(!label_ready){wchar_t name[120];swprintf(name,120,L"Local\\EndlessDepths.BossLabels.Ready.%lu",GetCurrentProcessId());label_ready=OpenEventW(SYNCHRONIZE,FALSE,name);}
 bool ready=label_ready&&WaitForSingleObject(label_ready,0)==WAIT_OBJECT_0;
 auto gauge=get<uintptr_t>(get<uintptr_t>(base+0x1e66400)+0x188);
 auto actor=get<uintptr_t>(gauge+0x90),layout=get<uintptr_t>(gauge+0x170),stats=get<uintptr_t>(actor+0x270);
 bool needed=ready&&!stop_requested&&valid(owner()+0x3470)&&get<int>(owner()+0x21b8)==3&&
  actor&&get<uintptr_t>(stats)==actor&&get<int>(stats+0x10)!=1&&get<int64_t>(stats+0x20)>0&&
  get<uint32_t>(get<uintptr_t>(actor+0x1688))==73402&&layout&&get<int>(gauge+0x78)==2;
 if(!needed){if(hidden_name_layout)restore_boss_name();return;}
 if(hidden_name_layout!=layout){restore_boss_name();
  if(!reinterpret_cast<bool(__fastcall*)(uintptr_t,int,bool)>(base+0x10f2d20)(layout,19,false))return;
  hidden_name_layout=layout;event("missing_boss_name_replaced",73402);
 }
 wcscpy(label_state->text,L"明智光秀");InterlockedExchange(&label_state->visible,1);
}
static void new_name(){
 if(!label_state)return;
 // Only this added boss needs the replacement name. The bounded alias table
 // is already owned by the runtime: no native UI/actor reads for other batches.
 bool candidate=false;
 if(entry_active&&!stop_requested)for(auto id:last_written)
  candidate|=endless::logical_id(boss_aliases,id)==1000014;
 if(!candidate){if(hidden_name_layout)restore_boss_name();return;}
 if(!label_ready){wchar_t name[120];swprintf(name,120,L"Local\\EndlessDepths.BossLabels.Ready.%lu",GetCurrentProcessId());label_ready=OpenEventW(SYNCHRONIZE,FALSE,name);}
 bool ready=label_ready&&WaitForSingleObject(label_ready,0)==WAIT_OBJECT_0;
 auto gauge=get<uintptr_t>(get<uintptr_t>(base+0x1e66400)+0x188);
 auto actor=get<uintptr_t>(gauge+0x90),layout=get<uintptr_t>(gauge+0x170),stats=get<uintptr_t>(actor+0x270);
 bool needed=ready&&!stop_requested&&valid(owner()+0x3470)&&get<int>(owner()+0x21b8)==3&&
  actor&&get<uintptr_t>(stats)==actor&&get<int>(stats+0x10)!=1&&get<int64_t>(stats+0x20)>0&&
  get<uint32_t>(get<uintptr_t>(actor+0x1688))==73402&&layout&&get<int>(gauge+0x78)==2;
 if(!needed){if(hidden_name_layout)restore_boss_name();return;}
 if(hidden_name_layout!=layout){restore_boss_name();
  if(!reinterpret_cast<bool(__fastcall*)(uintptr_t,int,bool)>(base+0x10f2d20)(layout,19,false))return;
  hidden_name_layout=layout;event("missing_boss_name_replaced",73402);
 }
 wcscpy(label_state->text,L"明智光秀");InterlockedExchange(&label_state->visible,1);
}
static void counters(){reads=mode_queries=calls=native_calls=restore_calls=hide_calls=0;}
static void ki_setup(bool active,bool net,bool registered,bool same,int world,int dead,float limit,bool recycled){
 memory.clear();entry_active=active;stop_requested=false;valid_floor=true;online=net;
 memset(dojo_recovery_actors,0,sizeof dojo_recovery_actors);
 if(registered)dojo_recovery_actors[0]={0x300000,0x500000,103};
 put<uintptr_t>(0x400040,same?0x300000:0x300100);put<uintptr_t>(0x300000+0x1688,0x500000);
 put<int>(0x300000,recycled?104:103);put<uintptr_t>(0x300000+0x270,0x400000);
 put<int>(owned+0x21b8,world);put<int>(0x400010,dead);put<float>(0x400068,100.f);put<float>(0x400074,limit);
 counters();
}
static void name_setup(bool active,bool contains,bool matches,bool alive,bool ready,bool hidden){
 memory.clear();entry_active=active;stop_requested=false;valid_floor=true;helper_ready=ready;label_ready=1;
 label={};hidden_name_layout=hidden?0x700000:0;label.visible=hidden;
 auto batch=endless::map_batch({4321,contains?1000014u:5570u,8995});CHECK(batch.valid);
 boss_aliases=batch.aliases;memcpy(last_written,batch.native.data(),sizeof last_written);
 put<uintptr_t>(base+0x1e66400,0x100000);put<uintptr_t>(0x100188,0x600000);
 put<uintptr_t>(0x600090,0x300000);put<uintptr_t>(0x600170,0x700000);put<int>(0x600078,2);
 put<uintptr_t>(0x300270,0x400000);put<uintptr_t>(0x400000,0x300000);
 put<int>(0x400010,alive?0:1);put<int64_t>(0x400020,alive?1000:0);
 put<uintptr_t>(0x301688,0x500000);put<uint32_t>(0x500000,matches?73402:407849);
 put<int>(owned+0x21b8,3);counters();
}
int main(){
 base=reinterpret_cast<uintptr_t>(&layout_call)-0x10f2d20;
 for(bool active:{false,true})for(bool net:{false,true})for(bool registered:{false,true})
 for(bool same:{false,true})for(int world:{0,1,3})for(int dead:{0,1})for(float limit:{-1.f,25.f,50.f,100.f})for(bool recycled:{false,true}){
  ki_setup(active,net,registered,same,world,dead,limit,recycled);old_ki(0x400040,1.f);
  auto rate=seen_limit;auto restored=peek<float>(0x400074);CHECK(native_calls==1&&calls==0);
  ki_setup(active,net,registered,same,world,dead,limit,recycled);new_ki(0x400040,1.f);
  CHECK(native_calls==1&&calls==0);CHECK(rate==seen_limit&&restored==peek<float>(0x400074));
  CHECK(!net||seen_limit==limit);CHECK(restored==limit);
 }
 ki_setup(true,true,false,false,3,0,-1,false);old_ki(0x400040,1.f);auto old_network=mode_queries;
 ki_setup(true,true,false,false,3,0,-1,false);new_ki(0x400040,1.f);auto new_network=mode_queries;
 CHECK(old_network==1&&new_network==0&&reads==0);
 for(bool active:{false,true})for(bool contains:{false,true})for(bool matches:{false,true})
 for(bool alive:{false,true})for(bool ready:{false,true})for(bool hidden:{false,true}){
  // A gauge for a boss outside the current batch is stale, handled below.
  if(matches&&!contains)continue;
  name_setup(active,contains,matches,alive,ready,hidden);old_name();
  auto visible=label.visible;auto layout=hidden_name_layout;auto restore=restore_calls;auto hide=hide_calls;
  name_setup(active,contains,matches,alive,ready,hidden);new_name();
  CHECK(label.visible==visible&&hidden_name_layout==layout&&restore_calls==restore&&hide_calls==hide);
  if(label.visible)CHECK(!wcscmp(label.text,L"明智光秀"));
 }
 name_setup(true,false,false,true,true,false);old_name();auto old_name_reads=reads;
 name_setup(true,false,false,true,true,false);new_name();auto new_name_reads=reads;
 CHECK(old_name_reads>0&&new_name_reads==0);
 name_setup(true,false,true,true,true,true);new_name();CHECK(!label.visible&&hidden_name_layout==0&&restore_calls==1);
 CHECK(endless::overlay_poll_ms(true,true)==50);CHECK(endless::overlay_poll_ms(true,false)==250);
 CHECK(endless::overlay_poll_ms(false,true)==250);CHECK(endless::overlay_poll_ms(false,false)==250);
 printf("{\"checks\":%u,\"status\":\"passed\",\"unrelated_ki_mode_queries\":[%u,%u],\"ordinary_batch_name_reads\":[%u,%u],\"hidden_overlay_polls_per_second\":[20,4],\"active_overlay_polls_per_second\":[20,20],\"live_game_test\":false}\n",checks,old_network,new_network,old_name_reads,new_name_reads);
}
