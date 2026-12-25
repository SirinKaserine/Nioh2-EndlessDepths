#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdint>
#include <cstdio>
#include <cwchar>
#include <cstring>
#include <atomic>
#include "../../SirinWeaponBag/Tools/minhook-1.3.4/include/MinHook.h"
static HMODULE module;static uintptr_t base;static FILE* log_file;static HANDLE request[4];static std::atomic<unsigned> calls{0};
template<class T>T get(uintptr_t p){T v{};SIZE_T n=0;if(p>65536)ReadProcessMemory(GetCurrentProcess(),(void*)p,&v,sizeof v,&n);return n==sizeof v?v:T{};}
static void event(const char* s,int a=0,int b=0,int c=0){fprintf(log_file,"{\"tick\":%llu,\"event\":\"%s\",\"a\":%d,\"b\":%d,\"c\":%d}\n",GetTickCount64(),s,a,b,c);fflush(log_file);}
using Update=void(__fastcall*)(uintptr_t);static Update original;
using Action=void(__fastcall*)(uintptr_t,int,int,float);static Action original_action;
static void __fastcall action_trace(uintptr_t m,int action,int arg,float blend){++calls;if(get<uintptr_t>(m+0x50)==get<uintptr_t>(base+0x1e661d0))event("player_action",action,get<int>(m+0x448),arg);original_action(m,action,arg,blend);--calls;}
static void __fastcall update(uintptr_t m){
 ++calls;auto o=get<uintptr_t>(base+0x1e19c90),actor=get<uintptr_t>(base+0x1e661d0),motion=get<uintptr_t>(get<uintptr_t>(actor+0x260)+8);
 if(o&&m==o+0x3470&&get<int>(o+0x21b4)==134&&get<int>(o+0x1d40)==0&&motion){
  const int ids[]={0xcbef,0xb70a,0x1817,0xf774};for(int i=0;i<4;++i)if(WaitForSingleObject(request[i],0)==WAIT_OBJECT_0){
   event("request_item",ids[i]);bool ok=reinterpret_cast<bool(__fastcall*)(uintptr_t,int,int,int,bool)>(base+0x8a5e40)(motion,ids[i],0,1,false);event("request_return",ok);
  }
  static int last=-1;int act=get<int>(get<uintptr_t>(motion+0x58));if(act!=last){event("motion",act,get<int>(motion+0x448),get<int>(motion+0x44c));last=act;}
 }
 original(m);--calls;
}
static DWORD WINAPI worker(void*){
 base=(uintptr_t)GetModuleHandleW(nullptr);wchar_t path[32768];GetModuleFileNameW(module,path,32768);auto slash=wcsrchr(path,L'\\');if(!slash)return 0;wcscpy(slash+1,L"travel-probe-events.ndjson");log_file=_wfopen(path,L"wb");
 unsigned char update_sig[]={0x48,0x8b,0xc4,0x57,0x41,0x54,0x41,0x55},action_sig[]={0x48,0x89,0x5c,0x24,0x08,0x48,0x89,0x6c,0x24,0x10};
 if(memcmp((void*)(base+0x98bb20),update_sig,sizeof update_sig)||memcmp((void*)(base+0x85ad50),action_sig,sizeof action_sig)){event("signature_rejected");return 0;}
 HMODULE pinned;GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,(LPCWSTR)&worker,&pinned);
 wchar_t name[120];const wchar_t* verbs[]={L"Travel",L"Branch",L"Fragment",L"Jutsu"};for(int i=0;i<4;++i){swprintf(name,120,L"Local\\EndlessDepths.TravelProbe.%ls.%lu",verbs[i],GetCurrentProcessId());request[i]=CreateEventW(nullptr,FALSE,FALSE,name);}
 swprintf(name,120,L"Local\\EndlessDepths.TravelProbe.Stop.%lu",GetCurrentProcessId());auto stop=CreateEventW(nullptr,TRUE,FALSE,name);
 if(MH_Initialize()!=MH_OK||MH_CreateHook((void*)(base+0x98bb20),(void*)&update,(void**)&original)!=MH_OK||MH_CreateHook((void*)(base+0x85ad50),(void*)&action_trace,(void**)&original_action)!=MH_OK||MH_EnableHook(MH_ALL_HOOKS)!=MH_OK){event("hook_failed");return 0;}
 event("ready");WaitForSingleObject(stop,INFINITE);MH_DisableHook(MH_ALL_HOOKS);while(calls.load())Sleep(5);event("stopped");fclose(log_file);for(auto h:request)CloseHandle(h);CloseHandle(stop);return 0;
}
BOOL WINAPI DllMain(HINSTANCE h,DWORD why,LPVOID){if(why==DLL_PROCESS_ATTACH){module=h;DisableThreadLibraryCalls(h);auto t=CreateThread(nullptr,0,worker,nullptr,0,nullptr);if(t)CloseHandle(t);}return TRUE;}
