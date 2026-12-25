#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <atomic>
#include "../../SirinWeaponBag/Tools/minhook-1.3.4/include/MinHook.h"

// Experimental milestone: append ONE new native three-boss set to Depths 26.
// Explicitly bounded to six fights, with original floor selection restored.
// No game files/save bytes patched; current offline session only.
static HMODULE module;static uintptr_t base;static wchar_t directory[32768];
static std::atomic<unsigned> calls{0};static FILE* log_file;
using Update=void(__fastcall*)(uintptr_t,float);static Update original;
static bool read(uintptr_t a,void* out,size_t n){SIZE_T got=0;return a>=65536&&a<0x7fffffffffff-n&&ReadProcessMemory(GetCurrentProcess(),(void*)a,out,n,&got)&&got==n;}
template<class T>T get(uintptr_t a){T out{};read(a,&out,sizeof out);return out;}
template<class T>void put(uintptr_t a,T value){memcpy((void*)a,&value,sizeof value);}
static void event(const char* name,int x=0,int y=0,int z=0){if(log_file){fprintf(log_file,"{\"tick\":%llu,\"event\":\"%s\",\"a\":%d,\"b\":%d,\"c\":%d}\n",(unsigned long long)GetTickCount64(),name,x,y,z);fflush(log_file);}}
static int phase=0;static float elapsed=0;static uint32_t saved[3]{},chosen[3]{};static bool saved_valid=false,appended=false,armed=false;
static uint64_t tick_last=0;static int last_started=-9,last_dead=-9;static uint64_t last_actor[3]{};static int64_t last_hp[3]{-1,-1,-1};
static uintptr_t owner(){return get<uintptr_t>(base+0x1e19c90);}
static bool valid(uintptr_t m){auto o=owner();return m==o+0x3470&&get<int>(o+0x21b4)==134&&get<int>(o+0x1d40)==0;}
static void restore(uintptr_t m){if(saved_valid&&valid(m)){memcpy((void*)(m+133*12),saved,sizeof saved);saved_valid=false;event("floor_selection_restored");}}
static bool choose(uintptr_t m){
 auto data=get<uintptr_t>(base+0x1e19c68),d=get<uintptr_t>(data+0x1b0),table=get<uintptr_t>(d+0x428);const auto n=get<uint32_t>(table+4);
 if(n<6||n>256)return false;memcpy(saved,(void*)(m+133*12),sizeof saved);saved_valid=true;
 unsigned selected=0;for(unsigned i=0;i<n&&selected<3;++i){auto row=table+8+i*0x34;auto id=get<uint32_t>(row+4),placement=get<uint32_t>(row+8);if(!id||!placement)continue;
  bool used=false;for(auto v:saved)used|=v==id;for(unsigned j=0;j<selected;++j)used|=chosen[j]==id;if(!used)chosen[selected++]=id;
 }return selected==3;
}
static void observe(uintptr_t m){
 if(GetTickCount64()-tick_last<100)return;tick_last=GetTickCount64();auto n=get<int>(m+0x798);auto dead=get<uint8_t>(m+0x7c2);
 if(n!=last_started||dead!=last_dead){last_started=n;last_dead=dead;event("native_wave_state",n,dead,phase);}
 auto b=get<uintptr_t>(m+0x780),e=get<uintptr_t>(m+0x788);if(e-b!=3*0x38)return;
 for(int i=0;i<3;++i){auto ent=get<uintptr_t>(b+i*0x38+8),actor=get<uintptr_t>(ent+8),stats=get<uintptr_t>(actor+0x270);int64_t hp=0;if(actor&&get<uintptr_t>(stats)==actor)hp=get<int64_t>(stats+0x18);
  if(actor!=last_actor[i]||hp!=last_hp[i]){last_actor[i]=actor;last_hp[i]=hp;event("boss_health",i+(appended?4:1),get<int>(actor),(int)hp);}
 }
}
static void __fastcall update(uintptr_t m,float dt){
 ++calls;
 if(valid(m)){
  int started=get<int>(m+0x798);if(!armed&&started>=1&&started<=3){armed=true;event("armed_for_one_extra_set");}
  if(armed&&!appended&&phase==0&&get<uint8_t>(m+0x7c2)){
   auto b=get<uintptr_t>(m+0x780),e=get<uintptr_t>(m+0x788);
   if(started==3&&e-b==3*0x38&&choose(m)){put<uint8_t>(m+0x7c2,0);phase=1;elapsed=0;event("third_boss_dead",chosen[0],chosen[1],chosen[2]);}
   else{armed=false;restore(m);event("extension_preconditions_failed");}
  }
  if(phase==1){
   put<uint8_t>(m+0x7c2,0);
   if(started<0){phase=0;armed=false;restore(m);event("cancelled_on_native_reset");}
   else if((elapsed+=dt)>=240){
    put<int>(m+0x798,-1);memcpy((void*)(m+133*12),chosen,sizeof chosen);event("reserving_extra_set");
    reinterpret_cast<void(__fastcall*)(uintptr_t)>(base+0x96b8c0)(m);
    reinterpret_cast<void(__fastcall*)(uintptr_t)>(base+0x9834f0)(m);
    phase=2;elapsed=0;appended=true;event("extra_set_loading");
   }
  }else if(phase==2){
   if((elapsed+=dt)>=300){put<uint8_t>(m+0x7c2,0);put<float>(m+0x7a0,0);put<int>(m+0x798,0);phase=3;event("extra_set_started");}
  }else if(phase==3&&get<uint8_t>(m+0x7c2)){restore(m);phase=4;event("six_wave_test_complete");}
 }else if(armed){phase=0;armed=false;saved_valid=false;event("left_test_floor");}
 original(m,dt);if(valid(m))observe(m);--calls;
}
static DWORD WINAPI worker(void*){
 GetModuleFileNameW(module,directory,32768);auto* slash=wcsrchr(directory,L'\\');if(!slash)return 0;*slash=0;base=(uintptr_t)GetModuleHandleW(nullptr);
 wchar_t path[32768];swprintf(path,32768,L"%ls\\six-wave-events.ndjson",directory);log_file=_wfopen(path,L"wb");
 const unsigned char signature[]={0x40,0x57,0x48,0x83,0xec,0x50,0x83,0xb9,0x98,0x07,0,0,0};unsigned char actual[sizeof signature];
 if(!read(base+0x98bcd0,actual,sizeof actual)||memcmp(actual,signature,sizeof signature)){event("signature_rejected");return 0;}
 const auto m=owner()+0x3470;if(!valid(m)){event("requires_offline_depths_26");return 0;}
 HMODULE pinned;GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,(LPCWSTR)&worker,&pinned);
 wchar_t name[120];swprintf(name,120,L"Local\\EndlessDepths.SixWave.Stop.%lu",GetCurrentProcessId());HANDLE stop=CreateEventW(nullptr,TRUE,FALSE,name);
 if(!stop||MH_Initialize()!=MH_OK||MH_CreateHook((void*)(base+0x98bcd0),(void*)&update,(void**)&original)!=MH_OK||MH_EnableHook((void*)(base+0x98bcd0))!=MH_OK){event("hook_failed");return 0;}
 event("six_wave_prototype_active");while(WaitForSingleObject(stop,50)==WAIT_TIMEOUT){}
 MH_DisableHook((void*)(base+0x98bcd0));while(calls.load())Sleep(5);
 // Existing live boss groups stay native-owned. Do not free or unload them here.
 restore(m);event("stopped_native_update_restored");if(log_file)fclose(log_file);CloseHandle(stop);return 0;
}
BOOL WINAPI DllMain(HINSTANCE h,DWORD why,LPVOID){if(why==DLL_PROCESS_ATTACH){module=h;DisableThreadLibraryCalls(h);HANDLE t=CreateThread(nullptr,0,worker,nullptr,0,nullptr);if(t)CloseHandle(t);}return TRUE;}
