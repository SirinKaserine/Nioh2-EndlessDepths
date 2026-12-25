#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <atomic>
#include "../../SirinWeaponBag/Tools/minhook-1.3.4/include/MinHook.h"

// Telemetry only: observe the native Mugen boss update. Do not initiate spawns.
static HMODULE module;
static uintptr_t base;
static wchar_t directory[32768];
static SRWLOCK lock=SRWLOCK_INIT;
static std::atomic<unsigned> calls{0};
using Update=void(__fastcall*)(uintptr_t,float);
static Update original;
static bool read(uintptr_t a,void* out,size_t n){SIZE_T got=0;return a>=65536&&a<0x7fffffffffff-n&&ReadProcessMemory(GetCurrentProcess(),(void*)a,out,n,&got)&&got==n;}
template<class T>T get(uintptr_t a){T out{};read(a,&out,sizeof out);return out;}
struct Entry{uint32_t placement=0,flags=0;uint64_t actor=0;float hp=0;uint32_t actor_id=0;};
struct Group{uint64_t address=0;int32_t state=0,condition=0;float delay=0;uint32_t count=0;Entry enemies[4]{};};
struct State{uint64_t manager=0;uint32_t thread=0;int32_t floor=0,started=0;uint32_t selected=0,all_dead=0,count=0;float player_hp=0;Group groups[8]{};};
struct Record{uint64_t tick=0;State state{};};
static Record queue[128];static unsigned queued=0;static std::atomic<unsigned> dropped{0};
static State last{};static uint64_t last_tick=0;
static State snapshot(uintptr_t m){
 State s;s.manager=m;s.thread=GetCurrentThreadId();const auto owner=get<uintptr_t>(base+0x1e19c90);
 if(m!=owner+0x3470)return s;
 s.floor=get<int32_t>(owner+0x21b4);s.started=get<int32_t>(m+0x798);s.selected=get<uint8_t>(m+0x7c1);s.all_dead=get<uint8_t>(m+0x7c2);
 const auto player=get<uintptr_t>(base+0x1e661d0),stats=get<uintptr_t>(player+0x270);
 if(get<uintptr_t>(stats)==player)s.player_hp=get<float>(stats+0x48);
 const auto begin=get<uintptr_t>(m+0x780),end=get<uintptr_t>(m+0x788);
 if(end<begin||(end-begin)%0x38||(end-begin)/0x38>8)return s;
 s.count=unsigned((end-begin)/0x38);
 for(unsigned i=0;i<s.count;++i){auto& g=s.groups[i];g.address=begin+i*0x38;g.state=get<int32_t>(g.address);g.condition=get<int32_t>(g.address+0x2c);g.delay=get<float>(g.address+0x30);
  const auto a=get<uintptr_t>(g.address+8),b=get<uintptr_t>(g.address+0x10);
  if(b<a||(b-a)%0x28||(b-a)/0x28>4)continue;g.count=unsigned((b-a)/0x28);
  for(unsigned j=0;j<g.count;++j){auto& e=g.enemies[j];const auto p=a+j*0x28;e.placement=get<uint32_t>(p);e.flags=get<uint32_t>(p+0x20);e.actor=get<uintptr_t>(p+8);
   if(e.actor){e.actor_id=get<uint32_t>(e.actor);const auto st=get<uintptr_t>(e.actor+0x270);if(get<uintptr_t>(st)==e.actor)e.hp=get<float>(st+0x48);}
  }
 }
 return s;
}
static void __fastcall update(uintptr_t m,float dt){
 ++calls;original(m,dt);const auto tick=GetTickCount64();const auto s=snapshot(m);
 if(memcmp(&s,&last,sizeof s)&&tick-last_tick>=25){last=s;last_tick=tick;if(TryAcquireSRWLockExclusive(&lock)){if(queued<128)queue[queued++]={tick,s};else ++dropped;ReleaseSRWLockExclusive(&lock);}else ++dropped;}
 --calls;
}
static void write_record(FILE* f,const Record& r){
 const auto& s=r.state;fprintf(f,"{\"tick\":%llu,\"manager\":\"0x%llx\",\"thread\":%u,\"floor\":%d,\"started\":%d,\"selected\":%u,\"all_dead\":%u,\"player_hp\":%.3f,\"groups\":[",(unsigned long long)r.tick,(unsigned long long)s.manager,s.thread,s.floor,s.started,s.selected,s.all_dead,(double)s.player_hp);
 for(unsigned i=0;i<s.count;++i){const auto& g=s.groups[i];fprintf(f,"%s{\"address\":\"0x%llx\",\"state\":%d,\"condition\":%d,\"delay\":%.3f,\"enemies\":[",i?",":"",(unsigned long long)g.address,g.state,g.condition,(double)g.delay);
  for(unsigned j=0;j<g.count;++j){const auto& e=g.enemies[j];fprintf(f,"%s{\"placement\":%u,\"actor\":\"0x%llx\",\"actor_id\":%u,\"flags\":%u,\"hp\":%.3f}",j?",":"",e.placement,(unsigned long long)e.actor,e.actor_id,e.flags,(double)e.hp);}fprintf(f,"]}");}
 fprintf(f,"]}\n");
}
static void status(const char* message){wchar_t path[32768];swprintf(path,32768,L"%ls\\mugen-probe-status.txt",directory);FILE* f=_wfopen(path,L"ab");if(f){fprintf(f,"%s\n",message);fclose(f);}}
static DWORD WINAPI worker(void*){
 GetModuleFileNameW(module,directory,32768);auto* slash=wcsrchr(directory,L'\\');if(!slash)return 0;*slash=0;base=(uintptr_t)GetModuleHandleW(nullptr);
 const unsigned char signature[]={0x40,0x57,0x48,0x83,0xec,0x50,0x83,0xb9,0x98,0x07,0,0,0};unsigned char actual[sizeof signature];
 if(!read(base+0x98bcd0,actual,sizeof actual)||memcmp(actual,signature,sizeof signature)){status("Unsupported Mugen update signature. No hook installed.");return 0;}
 HMODULE pinned;GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,(LPCWSTR)&worker,&pinned);
 wchar_t event_name[120];swprintf(event_name,120,L"Local\\EndlessDepths.Probe.Stop.%lu",GetCurrentProcessId());HANDLE stop=CreateEventW(nullptr,TRUE,FALSE,event_name);
 if(!stop||MH_Initialize()!=MH_OK||MH_CreateHook((void*)(base+0x98bcd0),(void*)&update,(void**)&original)!=MH_OK||MH_EnableHook((void*)(base+0x98bcd0))!=MH_OK){status("Probe hook setup failed.");return 0;}
 wchar_t path[32768];swprintf(path,32768,L"%ls\\mugen-events.ndjson",directory);FILE* output=_wfopen(path,L"wb");status("Active. Telemetry only; no gameplay data changes.");
 static Record pending[128];auto drain=[&](){AcquireSRWLockExclusive(&lock);unsigned n=queued;memcpy(pending,queue,n*sizeof(Record));queued=0;ReleaseSRWLockExclusive(&lock);if(output&&n){for(unsigned i=0;i<n;++i)write_record(output,pending[i]);fflush(output);}};
 while(WaitForSingleObject(stop,50)==WAIT_TIMEOUT)drain();
 MH_DisableHook((void*)(base+0x98bcd0));while(calls.load())Sleep(5);drain();if(output)fclose(output);CloseHandle(stop);status("Stopped; native update restored. DLL retained until game exit.");return 0;
}
BOOL WINAPI DllMain(HINSTANCE h,DWORD why,LPVOID){if(why==DLL_PROCESS_ATTACH){module=h;DisableThreadLibraryCalls(h);HANDLE t=CreateThread(nullptr,0,worker,nullptr,0,nullptr);if(t)CloseHandle(t);}return TRUE;}
