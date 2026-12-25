#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdint>
#include <cstdio>
#include <cwchar>
#include <cstring>
#include <atomic>
#include "boss_catalog.hpp"
#include "../../SirinWeaponBag/Tools/minhook-1.3.4/include/MinHook.h"
// Development helper only. A named event requests one native EnemyForceKill
// on the game update thread; never targets the player or unspawned enemies.
static HMODULE module;static uintptr_t base;static HANDLE request,awaken,rename_event,eye_event,arena_event;static FILE* log_file;static wchar_t arena_path[32768];
static std::atomic<unsigned> calls{0};
static uintptr_t hp_probe_actor=0;static int64_t hp_probe_before=0;static ULONGLONG hp_probe_until=0;
using Update=void(__fastcall*)(uintptr_t);static Update original;
template<class T>T get(uintptr_t p){T v{};SIZE_T n=0;if(p>65536)ReadProcessMemory(GetCurrentProcess(),(void*)p,&v,sizeof v,&n);return n==sizeof v?v:T{};}
static void event(const char* name,uintptr_t actor=0,int hp=0){if(log_file){fprintf(log_file,"{\"tick\":%llu,\"event\":\"%s\",\"actor\":%llu,\"hp\":%d}\n",(unsigned long long)GetTickCount64(),name,(unsigned long long)actor,hp);fflush(log_file);}}
using Action=void(__fastcall*)(uintptr_t,int,int,float);static Action original_action;
static void __fastcall action_trace(uintptr_t motion,int action,int arg,float blend){
 ++calls;auto actor=get<uintptr_t>(motion+0x50);auto ch=get<uint32_t>(get<uintptr_t>(actor+0x1688));
 if(actor==get<uintptr_t>(base+0x1e661d0))event("player_action",action,get<int>(motion+0x448));
 if(ch==496029||ch==738415||ch==591072||ch==937825||ch==391531||ch==219869){
  if(log_file){fprintf(log_file,"{\"tick\":%llu,\"event\":\"eye_action\",\"actor\":%llu,\"character\":%u,\"action\":%d,\"hp\":%lld}\n",GetTickCount64(),(unsigned long long)actor,ch,action,(long long)get<int64_t>(get<uintptr_t>(actor+0x270)+0x20));fflush(log_file);}
 }
 original_action(motion,action,arg,blend);--calls;
}
using EyeForm=void(__fastcall*)(uintptr_t,int);static EyeForm original_eye_form;
static uintptr_t first_phase_target=0;
using AIValue=int(__fastcall*)(uintptr_t,int);static AIValue original_ai_value;
static int __fastcall ai_value(uintptr_t ai,int key){
 ++calls;auto actor=get<uintptr_t>(get<uintptr_t>(ai+0x10));
 auto parent=get<uintptr_t>(get<uintptr_t>(get<uintptr_t>(actor+0x260)+8)+0x740);
 if(key==71&&first_phase_target&&(actor==first_phase_target||parent==first_phase_target)){
  auto st=get<uintptr_t>(actor+0x270);auto hp=get<int64_t>(st+0x20),cap=get<int64_t>(st+0x18);
  static unsigned logs=0;if(logs++<8)event("eye_native_ai_hp_query",actor,(int)hp);
  --calls;return hp>0&&cap>0?51+(int)(49*hp/cap):0;
 }
 auto result=original_ai_value(ai,key);--calls;return result;
}
static void __fastcall eye_form_trace(uintptr_t state,int form){
 ++calls;auto actor=get<uintptr_t>(state);
 if(actor==first_phase_target)event("eye_form_requested",actor,form);
 original_eye_form(state,form);--calls;
}
static bool test_floor(uintptr_t o){int f=get<int>(o+0x21b4);return f>=134&&f<=138&&get<int>(o+0x1d40)==0;}
static void act_one(uintptr_t m,int action){
 auto o=get<uintptr_t>(base+0x1e19c90);if(!o||m!=o+0x3470||!test_floor(o)){event("wrong_offline_floor");return;}
 auto b=get<uintptr_t>(m+0x780),e=get<uintptr_t>(m+0x788);if(e-b!=3*0x38||get<int>(m+0x798)<1){event("invalid_groups");return;}
 uintptr_t target=0;unsigned alive=0;
 for(int i=0;i<3;++i){auto g=b+i*0x38;if(get<int>(g)!=3)continue;auto eb=get<uintptr_t>(g+8),ee=get<uintptr_t>(g+16);if(ee-eb!=0x28){event("multiple_actors_in_group");return;}
  auto actor=get<uintptr_t>(eb+8),stats=get<uintptr_t>(actor+0x270);
  if(!actor||get<uintptr_t>(stats)!=actor||get<int>(stats+0x10)==1)continue;
  if(get<int>(actor)==100||get<int>(actor+0x16f4)!=-1){event("non_enemy_rejected",actor);return;}
  target=actor;++alive;
 }
 if(alive!=1){event("requires_single_living_boss",target,alive);return;}
 auto component=get<uintptr_t>(target+0x260);if(get<uintptr_t>(component)!=target){event("component_rejected",target);return;}
 auto stats=get<uintptr_t>(target+0x270);auto hp=get<int64_t>(stats+0x20);if(hp<=0||hp>10000000){event("invalid_hp",target,(int)hp);return;}
 if(action==3){
  auto ch=get<uint32_t>(get<uintptr_t>(target+0x1688));
  if(ch!=496029){event("eye_character_rejected",target,ch);return;}
  auto motion=get<uintptr_t>(component+8);if(!motion)return;
  *reinterpret_cast<int64_t*>(stats+0x20)=get<int64_t>(stats+0x18);
  reinterpret_cast<void(__fastcall*)(uintptr_t,int)>(base+0x7f9ad0)(target,2);
  reinterpret_cast<void(__fastcall*)(uintptr_t,int)>(base+0x7f9a60)(target,11);
  reinterpret_cast<void(__fastcall*)(uintptr_t,int)>(base+0x7f9c70)(target,0);
  auto form_state=get<uintptr_t>(target+0x450);int current=get<int>(form_state+0xc);int next=(current+1)%3;
  reinterpret_cast<void(__fastcall*)(uintptr_t,int)>(base+0x8ab770)(motion,177+next);
  first_phase_target=target;
  event("eye_opening_requested",target,177+next);return;
 }
 if(action==1){
  auto ch=get<uint32_t>(get<uintptr_t>(target+0x1688));
  if(ch!=205343&&ch!=387580&&ch!=360226&&ch!=317495){event("ai_test_character_rejected",target,ch);return;}
  auto flags=reinterpret_cast<uint64_t*>(o+0x290);*flags&=~(uint64_t(1)<<50);
  auto manager=get<uintptr_t>(o+8);if(!manager)return;
  reinterpret_cast<void(__fastcall*)(uintptr_t,const char*,uintptr_t,int)>(base+0x972b10)(manager,"create_boss_character",target,0);
  event("native_boss_start_script",target,ch);
  return;
 }
 if(action==2){
  auto ch=get<uint32_t>(get<uintptr_t>(target+0x1688));
  const wchar_t* name=nullptr;for(const auto& boss:endless::bosses)if(boss.character==ch){name=boss.name;break;}
  if(!name)return;
  auto gauge=get<uintptr_t>(get<uintptr_t>(base+0x1e66400)+0x188);
  if(get<uintptr_t>(gauge+0x90)!=target){event("gauge_target_rejected",target);return;}
  auto layout=get<uintptr_t>(gauge+0x170);if(!layout)return;
  bool result=reinterpret_cast<bool(__fastcall*)(uintptr_t,int,bool)>(base+0x10f2d20)(layout,19,false);
  event("native_name_hidden",target,result);return;
 }
 event("native_enemy_force_kill",target,(int)hp);
 reinterpret_cast<void(__fastcall*)(uintptr_t,int,bool)>(base+0x8923e0)(component,0,false);
 event("native_kill_returned",target,(int)get<int64_t>(stats+0x20));
}
static void arena_test(uintptr_t m){
 auto o=get<uintptr_t>(base+0x1e19c90),player=get<uintptr_t>(base+0x1e661d0);
 if(!o||m!=o+0x3470||!test_floor(o)||get<int>(player)!=100)return;
 auto f=_wfopen(arena_path,L"rb");if(!f)return;char command[32]{};alignas(16) float pos[4]={0,0,0,1};
 int n=fscanf(f,"%31s %f %f %f",command,&pos[0],&pos[1],&pos[2]);fclose(f);
 if(n>=1&&!strcmp(command,"crucible")&&get<int>(o+0x21b8)==4){
  reinterpret_cast<uintptr_t(__fastcall*)(uintptr_t,int)>(base+0x995260)(o+0x21b0,3);
  event("test_treasure_to_crucible");return;
 }
 if(n>=1&&!strcmp(command,"boat")&&get<int>(o+0x21b8)==1){
  reinterpret_cast<uintptr_t(__fastcall*)(uintptr_t,int)>(base+0x995260)(o+0x21b0,2);
  event("test_boat_requested");return;
 }
 if(get<int>(o+0x21b8)!=3)return;
 if(n==4&&!strcmp(command,"warp")&&pos[0]>14000&&pos[0]<22000&&pos[1]>60&&pos[1]<900&&pos[2]>11000&&pos[2]<15000){
  reinterpret_cast<void(__fastcall*)(uintptr_t,void*)>(base+0x801930)(player,pos);
  *reinterpret_cast<uint8_t*>(player+0x528)=1;*reinterpret_cast<uint16_t*>(player+0x52a)=0x100;
  event("test_warp",(uintptr_t)pos[0],(int)pos[2]);
 }else if(n>=1&&(!strcmp(command,"umi_recover")||!strcmp(command,"umi_jump")||!strcmp(command,"umi_stage"))){
  auto b=get<uintptr_t>(m+0x780),e=get<uintptr_t>(m+0x788);if(e-b!=3*0x38)return;
  for(auto g=b;g<e;g+=0x38){auto actor=get<uintptr_t>(get<uintptr_t>(g+8)+8),st=get<uintptr_t>(actor+0x270);
   auto motion=get<uintptr_t>(get<uintptr_t>(actor+0x260)+8);
   if(get<int>(g)!=3||get<uint32_t>(get<uintptr_t>(actor+0x1688))!=391531||get<uintptr_t>(st)!=actor||get<int>(st+0x10)==1||get<int>(get<uintptr_t>(motion+0x58))>=10000)continue;
   reinterpret_cast<void(__fastcall*)(uintptr_t)>(base+0x7f8d20)(st+0x40);
   reinterpret_cast<void(__fastcall*)(uintptr_t)>(base+0x7eb380)(st+0x40);
   if(!strcmp(command,"umi_stage")){
    alignas(16) float bp[4]={16800,100,13000,1},pp[4]={16800,100,14200,1};
    for(auto target:{actor,player}){
     reinterpret_cast<void(__fastcall*)(uintptr_t,void*)>(base+0x801930)(target,target==actor?bp:pp);
     *reinterpret_cast<uint8_t*>(target+0x528)=1;*reinterpret_cast<uint16_t*>(target+0x52a)=0x100;
    }
   }
   if(!strcmp(command,"umi_jump")){
    int test_action=n>=2?(int)pos[0]:3172;if(test_action!=13&&test_action!=3000&&test_action!=177&&(test_action<3154||test_action>3195))return;
    reinterpret_cast<void(__fastcall*)(uintptr_t,int,int,float)>(base+0x85ad50)(motion,test_action,-1,0.0f);
   }
   else reinterpret_cast<void(__fastcall*)(uintptr_t,int)>(base+0x8ab770)(motion,0);
   event("umi_recovery_test",actor,(int)get<float>(st+0x48));
  }
 }else if(n>=1&&(!strcmp(command,"realm_on")||!strcmp(command,"realm_off"))){
  bool active=!strcmp(command,"realm_on");
  reinterpret_cast<void(__fastcall*)(uintptr_t,int,bool,uint8_t)>(base+0x998580)(o+0x3d30,0x7fffffff,active,4);
  event("test_world_dark_realm",o+0x3d30,get<uint8_t>(o+0x3de0));
 }else if(n>=1&&!strcmp(command,"owl_empty")){
  auto b=get<uintptr_t>(m+0x780),e=get<uintptr_t>(m+0x788);if(e-b!=3*0x38)return;
  for(auto g=b;g<e;g+=0x38){auto actor=get<uintptr_t>(get<uintptr_t>(g+8)+8),st=get<uintptr_t>(actor+0x270);
   if(get<int>(g)==3&&get<uint32_t>(get<uintptr_t>(actor+0x1688))==880916&&get<uintptr_t>(st)==actor&&get<int>(st+0x10)!=1){
    reinterpret_cast<void(__fastcall*)(uintptr_t,float)>(base+0x8023b0)(st+0x40,0.0f);event("owl_ki_depleted_test",actor);
   }
  }
 }else if(n>=1&&(!strcmp(command,"eye_low")||!strcmp(command,"eye_finish")||!strcmp(command,"eye_empty"))){
  auto b=get<uintptr_t>(m+0x780),e=get<uintptr_t>(m+0x788);if(e-b!=3*0x38)return;
  uintptr_t parent=0;
  for(auto g=b;g<e;g+=0x38){auto actor=get<uintptr_t>(get<uintptr_t>(g+8)+8);
   if(get<int>(g)==3&&get<uint32_t>(get<uintptr_t>(actor+0x1688))==496029)parent=actor;
  }
  if(!parent)return;
  auto manager=get<uintptr_t>(base+0x1e66190),begin=get<uintptr_t>(manager+8),end=get<uintptr_t>(manager+16);
  if(!begin||end<begin||end-begin>65536)return;
  uintptr_t bodies[4]={parent,0,0,0};
  for(auto bucket=begin;bucket<end;bucket+=16){auto node=get<uintptr_t>(bucket);
   for(int i=0;node&&i<2000;++i){auto actor=node-0xe8;auto ch=get<uint32_t>(get<uintptr_t>(actor+0x1688));
    int index=ch==738415?1:ch==591072?2:ch==937825?3:0;
    if(index&&get<uintptr_t>(get<uintptr_t>(get<uintptr_t>(actor+0x260)+8)+0x740)==parent)bodies[index]=actor;
    auto next=get<uintptr_t>(node);if(next==node)break;node=next;
   }
  }
  for(auto actor:bodies){auto st=get<uintptr_t>(actor+0x270);if(!actor||get<uintptr_t>(st)!=actor||get<int>(st+0x10)==1||get<int64_t>(st+0x18)<270000||get<int64_t>(st+0x18)>300000)return;}
  if(!strcmp(command,"eye_empty")){
   for(auto actor:bodies)reinterpret_cast<void(__fastcall*)(uintptr_t,float)>(base+0x8023b0)(get<uintptr_t>(actor+0x270)+0x40,0.0f);
   event("eye_ki_depleted_test",parent);return;
  }
  int target_hp=!strcmp(command,"eye_finish")?1:50000;
  for(auto actor:bodies)*reinterpret_cast<int64_t*>(get<uintptr_t>(actor+0x270)+0x20)=target_hp;
  event("eye_low_health_test",parent,target_hp);
 }else if(n>=1&&!strcmp(command,"heal_kill")){
  auto st=get<uintptr_t>(player+0x270);auto hp=get<int64_t>(st+0x20);
  if(get<uintptr_t>(st)!=player||get<int>(st+0x10)==1||hp<1000)return;
  hp_probe_actor=player;hp_probe_before=hp;hp_probe_until=GetTickCount64()+2000;
  *reinterpret_cast<int64_t*>(st+0x20)=hp-123;
  event("heal_probe_before_kill",player,(int)get<int64_t>(st+0x20));act_one(m,0);
 }else if(n>=1&&(!strcmp(command,"jutsu")||!strcmp(command,"travel")||!strcmp(command,"leave"))){
  int item=!strcmp(command,"leave")?0xb70a:!strcmp(command,"jutsu")?0xf774:0xcbef;auto motion=get<uintptr_t>(get<uintptr_t>(player+0x260)+8);
  auto ok=reinterpret_cast<bool(__fastcall*)(uintptr_t,int,int,int,bool)>(base+0x8a5e40)(motion,item,0,1,false);event("test_return_item",item,ok);
 }
}
static void __fastcall update(uintptr_t m){++calls;if(WaitForSingleObject(arena_event,0)==WAIT_OBJECT_0)arena_test(m);if(WaitForSingleObject(request,0)==WAIT_OBJECT_0)act_one(m,0);if(WaitForSingleObject(awaken,0)==WAIT_OBJECT_0)act_one(m,1);if(WaitForSingleObject(rename_event,0)==WAIT_OBJECT_0)act_one(m,2);if(WaitForSingleObject(eye_event,0)==WAIT_OBJECT_0)act_one(m,3);original(m);
 if(hp_probe_actor&&GetTickCount64()>=hp_probe_until){auto st=get<uintptr_t>(hp_probe_actor+0x270);event("heal_probe_after_kill",hp_probe_actor,(int)get<int64_t>(st+0x20));if(get<uintptr_t>(st)==hp_probe_actor&&get<int64_t>(st+0x20)==hp_probe_before-123){*reinterpret_cast<int64_t*>(st+0x20)=hp_probe_before;event("hp_probe_restored",hp_probe_actor,(int)hp_probe_before);}hp_probe_actor=0;}
 --calls;}
static DWORD WINAPI worker(void*){
 base=(uintptr_t)GetModuleHandleW(nullptr);wchar_t path[32768];GetModuleFileNameW(module,path,32768);auto slash=wcsrchr(path,L'\\');if(!slash)return 0;wcscpy(slash+1,L"native-test-events.ndjson");log_file=_wfopen(path,L"wb");
 wcscpy(slash+1,L"arena-test-request.txt");wcscpy(arena_path,path);
 const unsigned char expected[]={0x48,0x8b,0xc4,0x57,0x41,0x54,0x41,0x55,0x41,0x56,0x41,0x57,0x48,0x83,0xec,0x40};
 if(memcmp((void*)(base+0x98bb20),expected,sizeof expected)){event("signature_rejected");return 0;}
 unsigned char kill_signature[]={0x48,0x83,0xec,0x58,0xc7,0x44,0x24,0x40,0xff,0xff,0xff,0xff};
 if(memcmp((void*)(base+0x8923e0),kill_signature,sizeof kill_signature)){event("kill_signature_rejected");return 0;}
 const unsigned char action_signature[]={0x48,0x89,0x5c,0x24,0x08,0x48,0x89,0x6c,0x24,0x10};
 if(memcmp((void*)(base+0x85ad50),action_signature,sizeof action_signature)){event("action_signature_rejected");return 0;}
 const unsigned char eye_signature[]={0x48,0x89,0x5c,0x24,0x08,0x48,0x89,0x74,0x24,0x10};
 if(memcmp((void*)(base+0x8ab770),eye_signature,sizeof eye_signature)){event("eye_motion_signature_rejected");return 0;}
 const unsigned char script_signature[]={0x40,0x53,0x55,0x56,0x57,0x41,0x56,0x48,0x83,0xec,0x70};
 if(memcmp((void*)(base+0x972b10),script_signature,sizeof script_signature)){event("script_signature_rejected");return 0;}
 HMODULE pinned;GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,(LPCWSTR)&worker,&pinned);
 wchar_t name[120];swprintf(name,120,L"Local\\EndlessDepths.NativeTest.Kill.%lu",GetCurrentProcessId());request=CreateEventW(nullptr,FALSE,FALSE,name);
 swprintf(name,120,L"Local\\EndlessDepths.NativeTest.Stop.%lu",GetCurrentProcessId());auto stop=CreateEventW(nullptr,TRUE,FALSE,name);
 swprintf(name,120,L"Local\\EndlessDepths.NativeTest.Awaken.%lu",GetCurrentProcessId());awaken=CreateEventW(nullptr,FALSE,FALSE,name);
 swprintf(name,120,L"Local\\EndlessDepths.NativeTest.Rename.%lu",GetCurrentProcessId());rename_event=CreateEventW(nullptr,FALSE,FALSE,name);
 swprintf(name,120,L"Local\\EndlessDepths.NativeTest.Eye.%lu",GetCurrentProcessId());eye_event=CreateEventW(nullptr,FALSE,FALSE,name);
 swprintf(name,120,L"Local\\EndlessDepths.NativeTest.Arena.%lu",GetCurrentProcessId());arena_event=CreateEventW(nullptr,FALSE,FALSE,name);
 const unsigned char warp_signature[]={0x0f,0x28,0x02,0x66,0x0f,0x7f,0x81,0xf0,0,0,0,0xc3};
 if(memcmp((void*)(base+0x801930),warp_signature,sizeof warp_signature)){event("warp_signature_rejected");return 0;}
 if(memcmp((void*)(base+0x8016d0),action_signature,sizeof action_signature)){event("form_signature_rejected");return 0;}
 const unsigned char realm_signature[]={0x48,0x89,0x5c,0x24,0x10,0x48,0x89,0x6c,0x24,0x18,0x56,0x57,0x41,0x56};
 if(memcmp((void*)(base+0x998580),realm_signature,sizeof realm_signature)){event("realm_signature_rejected");return 0;}
 const unsigned char variable_signature[]={0x40,0x57,0x48,0x83,0xec,0x40,0x48,0x8b,0xf9,0x83,0xfa,0x6d};
 // Production runtime owns the AI variable hook; this probe does not replace it.
 if(!request||!stop||MH_Initialize()!=MH_OK||MH_CreateHook((void*)(base+0x98bb20),(void*)&update,(void**)&original)!=MH_OK||MH_CreateHook((void*)(base+0x85ad50),(void*)&action_trace,(void**)&original_action)!=MH_OK||MH_CreateHook((void*)(base+0x8016d0),(void*)&eye_form_trace,(void**)&original_eye_form)!=MH_OK||MH_EnableHook(MH_ALL_HOOKS)!=MH_OK){event("hook_failed");return 0;}
 event("native_test_ready");while(WaitForSingleObject(stop,50)==WAIT_TIMEOUT){}
 MH_DisableHook(MH_ALL_HOOKS);while(calls.load())Sleep(5);event("stopped");CloseHandle(request);CloseHandle(awaken);CloseHandle(rename_event);CloseHandle(eye_event);CloseHandle(arena_event);CloseHandle(stop);fclose(log_file);return 0;
}
BOOL WINAPI DllMain(HINSTANCE h,DWORD why,LPVOID){if(why==DLL_PROCESS_ATTACH){module=h;DisableThreadLibraryCalls(h);auto t=CreateThread(nullptr,0,worker,nullptr,0,nullptr);if(t)CloseHandle(t);}return TRUE;}
