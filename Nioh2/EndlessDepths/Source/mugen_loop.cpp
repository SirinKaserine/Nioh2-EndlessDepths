#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <atomic>
#include "rules.hpp"
#include "../../SirinWeaponBag/Tools/minhook-1.3.4/include/MinHook.h"
// Bounded resource-recycling experiment. Native pool subset, four extra sets.
static HMODULE module;static uintptr_t base;static wchar_t directory[32768];static FILE* log_file;
static std::atomic<unsigned> calls{0};static std::atomic<bool> stop_requested{false},stop_done{false};
using Update=void(__fastcall*)(uintptr_t,float);static Update original;
using Reserve=void(__fastcall*)(uintptr_t);static Reserve original_reserve;
template<class T>T get(uintptr_t a){T v{};SIZE_T n=0;if(a>=65536)ReadProcessMemory(GetCurrentProcess(),(void*)a,&v,sizeof v,&n);return n==sizeof v?v:T{};}
template<class T>void put(uintptr_t a,T v){memcpy((void*)a,&v,sizeof v);}
static void event(const char* name,int64_t a=0,int64_t b=0,int64_t c=0){if(log_file){fprintf(log_file,"{\"tick\":%llu,\"event\":\"%s\",\"a\":%lld,\"b\":%lld,\"c\":%lld}\n",(unsigned long long)GetTickCount64(),name,(long long)a,(long long)b,(long long)c);fflush(log_file);}}
static uintptr_t owner(){return get<uintptr_t>(base+0x1e19c90);}
static bool valid(uintptr_t m){auto o=owner();return o&&m==o+0x3470&&get<int>(o+0x21b4)==134&&get<int>(o+0x1d40)==0;}
static uint32_t saved[3]{};static bool saved_valid=false,armed=false;static int phase=0,sets=0;static float elapsed=0;static uintptr_t seen[3]{};static bool defeated[3]{};
static std::vector<uint32_t> pool,history{6158,1972,7325,4321,5570,8995};static std::mt19937 rng;
static void restore(uintptr_t m){if(saved_valid&&valid(m)){memcpy((void*)(m+133*12),saved,sizeof saved);saved_valid=false;event("selection_restored");}}
static bool choose(uintptr_t m){
 auto next=endless::draw(pool,history,3,10,rng);if(next.size()!=3){event("pool_exhausted");return false;}
 if(!saved_valid){memcpy(saved,(void*)(m+133*12),sizeof saved);saved_valid=true;}
 memcpy((void*)(m+133*12),next.data(),12);event("selected",next[0],next[1],next[2]);return true;
}
static void reset_observation(){memset(seen,0,sizeof seen);memset(defeated,0,sizeof defeated);}
static bool unload_old(uintptr_t m){
 auto b=get<uintptr_t>(m+0x780),e=get<uintptr_t>(m+0x788);if(e-b!=3*0x38)return false;
 uint32_t assets[3]{};auto data=get<uintptr_t>(base+0x1e19c68),tables=get<uintptr_t>(data+0x38);
 for(int i=0;i<3;++i){auto eb=get<uintptr_t>(b+i*0x38+8),ee=get<uintptr_t>(b+i*0x38+16);if(ee-eb!=0x28)return false;
  auto actor=get<uintptr_t>(eb+8);if(actor){auto stats=get<uintptr_t>(actor+0x270);if(get<uintptr_t>(stats)!=actor||get<int>(stats+0x10)!=1)return false;}
  auto row=reinterpret_cast<uintptr_t(__fastcall*)(uintptr_t,int)>(base+0x68fd30)(tables,get<int>(eb));if(!row)return false;
  assets[i]=reinterpret_cast<uint32_t(__fastcall*)(uint32_t)>(base+0x971960)(get<uint32_t>(row));if(assets[i]<=100)return false;
 }
 for(auto asset:assets){event("unload_asset",asset);reinterpret_cast<void(__fastcall*)(uint32_t,uint32_t,bool)>(base+0x9887b0)(asset,asset,false);}
 return true;
}
static void observe(uintptr_t m){
 auto b=get<uintptr_t>(m+0x780),e=get<uintptr_t>(m+0x788);if(e-b!=3*0x38)return;
 for(int i=0;i<3;++i){auto g=b+i*0x38;if(get<int>(g)!=3)continue;auto eb=get<uintptr_t>(g+8);auto actor=get<uintptr_t>(eb+8);if(!actor)continue;auto stats=get<uintptr_t>(actor+0x270);if(get<uintptr_t>(stats)!=actor)continue;
  if(seen[i]!=actor){seen[i]=actor;auto id=get<uint32_t>(eb+0x20);if(sets>0)endless::remember(history,id,10);event("boss_spawned",sets*3+i+1,id,get<int64_t>(stats+0x18));}
  if(!defeated[i]&&get<int>(stats+0x10)==1){defeated[i]=true;event("boss_defeated",sets*3+i+1,get<uint32_t>(eb+0x20));}
 }
}
static void __fastcall reserve(uintptr_t m){
 ++calls;
 if(valid(m)&&!stop_requested){
  if(get<uint8_t>(m+0x7c1)){choose(m);phase=0;armed=false;reset_observation();event("native_retry_reservation");}
 }
 original_reserve(m);--calls;
}
static void __fastcall update(uintptr_t m,float dt){
 ++calls;
 if(stop_requested){restore(m);stop_done=true;original(m,dt);--calls;return;}
 if(valid(m)){
  observe(m);int started=get<int>(m+0x798);
  auto player=get<uintptr_t>(base+0x1e661d0),stats=get<uintptr_t>(player+0x270);bool player_dead=get<uintptr_t>(stats)==player&&get<int>(stats+0x10)==1;
  if(!armed&&started>=1&&started<=3){armed=true;event("armed",sets);}
  if(armed&&phase==0&&get<uint8_t>(m+0x7c2)){
   if(sets>=4){restore(m);armed=false;phase=9;event("bounded_loop_complete",sets);}
   else{put<uint8_t>(m+0x7c2,0);elapsed=0;phase=1;event("set_defeated",sets);}
  }
  if(phase==1){
   put<uint8_t>(m+0x7c2,0);
   if(started<0||player_dead){phase=0;armed=false;elapsed=0;event("cancelled_on_death");}
   else if((elapsed+=dt)>=300){
    put<int>(m+0x798,-1);
    if(unload_old(m)&&choose(m)){
     original_reserve(m);reinterpret_cast<void(__fastcall*)(uintptr_t)>(base+0x9834f0)(m);
     ++sets;phase=2;elapsed=0;reset_observation();event("loading_set",sets);
    }else{phase=8;event("recycle_failed_waiting_for_exit");}
   }
  }else if(phase==2){
   if(player_dead){phase=0;armed=false;event("cancelled_loading_on_death");}
   else if((elapsed+=dt)>=300){put<uint8_t>(m+0x7c2,0);put<float>(m+0x7a0,0);put<int>(m+0x798,0);phase=0;event("set_started",sets);}
  }
 }else if(armed){armed=false;phase=0;saved_valid=false;event("left_test_floor");}
 original(m,dt);if(valid(m))observe(m);--calls;
}
static DWORD WINAPI worker(void*){
 base=(uintptr_t)GetModuleHandleW(nullptr);GetModuleFileNameW(module,directory,32768);auto slash=wcsrchr(directory,L'\\');if(!slash)return 0;*slash=0;
 wchar_t path[32768];swprintf(path,32768,L"%ls\\loop-events.ndjson",directory);log_file=_wfopen(path,L"wb");rng.seed(static_cast<uint32_t>(GetTickCount64()));
 const unsigned char expected[]={0x40,0x57,0x48,0x83,0xec,0x50,0x83,0xb9,0x98,0x07,0,0,0};
 if(memcmp((void*)(base+0x98bcd0),expected,sizeof expected)){event("signature_rejected");return 0;}
 if(!valid(owner()+0x3470)){event("requires_offline_depths_26");return 0;}
 auto data=get<uintptr_t>(base+0x1e19c68),d=get<uintptr_t>(data+0x1b0),table=get<uintptr_t>(d+0x428);if(get<uint32_t>(table+4)!=41){event("unknown_boss_table");return 0;}
 for(unsigned i=0;i<12;++i)pool.push_back(get<uint32_t>(table+8+i*0x34+4));
 HMODULE pinned;GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,(LPCWSTR)&worker,&pinned);
 wchar_t name[120];swprintf(name,120,L"Local\\EndlessDepths.Loop.Stop.%lu",GetCurrentProcessId());auto stop=CreateEventW(nullptr,TRUE,FALSE,name);
 if(!stop||MH_Initialize()!=MH_OK||MH_CreateHook((void*)(base+0x98bcd0),(void*)&update,(void**)&original)!=MH_OK||MH_CreateHook((void*)(base+0x96b8c0),(void*)&reserve,(void**)&original_reserve)!=MH_OK||MH_EnableHook(MH_ALL_HOOKS)!=MH_OK){event("hook_failed");return 0;}
 event("bounded_loop_active",4,12,10);while(WaitForSingleObject(stop,50)==WAIT_TIMEOUT){}
 stop_requested=true;while(!stop_done)Sleep(10);MH_DisableHook(MH_ALL_HOOKS);while(calls.load())Sleep(5);event("stopped");fclose(log_file);CloseHandle(stop);return 0;
}
BOOL WINAPI DllMain(HINSTANCE h,DWORD why,LPVOID){if(why==DLL_PROCESS_ATTACH){module=h;DisableThreadLibraryCalls(h);auto t=CreateThread(nullptr,0,worker,nullptr,0,nullptr);if(t)CloseHandle(t);}return TRUE;}
