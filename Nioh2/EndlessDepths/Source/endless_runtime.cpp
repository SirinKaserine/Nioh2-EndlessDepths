#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <atomic>
#include "rules.hpp"
#include "boss_catalog.hpp"
#include "pool_config.hpp"
#include "../../SirinWeaponBag/Tools/minhook-1.3.4/include/MinHook.h"
// Development alpha: native pool, resource recycling, loot suppression and jutsu refill.
static HMODULE module;static uintptr_t base;static wchar_t directory[32768];static FILE* log_file;
static std::atomic<unsigned> calls{0};static std::atomic<bool> stop_requested{false},stop_done{false};
using Update=void(__fastcall*)(uintptr_t,float);static Update original;
using Reserve=void(__fastcall*)(uintptr_t);static Reserve original_reserve;
using Reset=void(__fastcall*)(uintptr_t);static Reset original_reset;
#ifdef ENDLESS_PROFILE
static thread_local uint64_t profile_reads=0;
#endif
template<class T>T get(uintptr_t a){
#ifdef ENDLESS_PROFILE
 ++profile_reads;
#endif
 T v{};SIZE_T n=0;if(a>=65536)ReadProcessMemory(GetCurrentProcess(),(void*)a,&v,sizeof v,&n);return n==sizeof v?v:T{};}
template<class T>void put(uintptr_t a,T v){memcpy((void*)a,&v,sizeof v);}
static void event(const char* name,int64_t a=0,int64_t b=0,int64_t c=0){if(log_file){fprintf(log_file,"{\"tick\":%llu,\"event\":\"%s\",\"a\":%lld,\"b\":%lld,\"c\":%lld}\n",(unsigned long long)GetTickCount64(),name,(long long)a,(long long)b,(long long)c);fflush(log_file);}}
// This manager lives in the executable's static data for the process lifetime.
static uintptr_t owner(){static uintptr_t cached=0;if(!cached)cached=get<uintptr_t>(base+0x1e19c90);return cached;}
static std::atomic<bool> framework_enabled{true}, framework_ready{false};
static bool menu_suspended_visit=false;
static std::atomic<bool> entry_active{false};
#include "mode_rules.hpp"
static std::atomic<endless::SessionMode> session_mode{endless::SessionMode::Infinite};
static bool infinite_mode(){return entry_active&&session_mode==endless::SessionMode::Infinite;}
static bool expedition_mode(){return entry_active&&session_mode==endless::SessionMode::Expedition;}
static bool load_pool_settings();
static HANDLE pool_reload_event=nullptr;
static bool valid(uintptr_t m){if(!entry_active)return false;auto o=owner();return o&&m==o+0x3470&&endless::native_floor_valid(session_mode,get<int>(o+0x21b4))&&get<int>(o+0x1d40)==0;}
static uint32_t saved[3]{};static bool saved_valid=false,armed=false;static int phase=0,sets=0;static float elapsed=0;static uintptr_t seen[3]{};static bool defeated[3]{};
static uintptr_t saved_owner=0;static uint32_t last_written[3]{};
static std::vector<uint32_t> pool,history;static std::mt19937 rng;static int max_sets=0;static bool supplies=true,block_loot=true;
static std::vector<uint32_t> custom_pool;static int pool_preset=0;
static std::array<std::vector<uint32_t>,2> player_pools;
static std::array<endless::Alias,3> boss_aliases{};
static bool needs_refresh=true;
static int saved_floor=134,selected_floor=0;
static bool revenge_enabled=false,player_was_dead=false;
static uint32_t revenge_pending=0,encounter_boss=0;static uintptr_t encounter_actor=0;
#include "boss_names.hpp"
#include "run_records.hpp"
#include "session_resume.hpp"
#include "eye_otakemaru.hpp"
#include "dark_realm.hpp"
#include "boss_balance.hpp"
#include "uminyudo.hpp"
#include "arena_props.hpp"
#include "companion.hpp"
#include "native_signatures.hpp"
#include "start_helpers.hpp"
#include "fast_travel.hpp"
#include "infinite_supplies.hpp"
static void save_history(){wchar_t path[32768];swprintf(path,32768,L"%ls\\history.txt",directory);auto f=_wfopen(path,L"wb");if(f){for(auto id:history)fprintf(f,"%u\n",id);fclose(f);}}
using DropItems=void(__fastcall*)(uintptr_t,uintptr_t,bool,bool,float);static DropItems original_items;
static bool current_boss(uintptr_t actor){
 auto m=owner()+0x3470;if(!actor||!valid(m)||get<int>(actor)==100)return false;
 auto b=get<uintptr_t>(m+0x780),e=get<uintptr_t>(m+0x788);if(e-b!=3*0x38)return false;
 for(int i=0;i<3;++i){auto eb=get<uintptr_t>(b+i*0x38+8);if(get<uintptr_t>(eb+8)==actor)return true;}return eye_parent_for(actor)!=0;
}
static void __fastcall drop_items(uintptr_t actor,uintptr_t position,bool a,bool b,float c){++calls;if(infinite_mode()&&block_loot&&!stop_requested&&current_boss(actor))event("equipment_drop_blocked",get<int>(actor));else original_items(actor,position,a,b,c);--calls;}
// Amrita uses the untouched native drop/absorption path, including kill rewards.
// Buff durations remain native. Only prepared jutsu quantities are replenished.
static void refill_jutsu(){
 if(!supplies)return;auto inventory=get<uintptr_t>(base+0x1e66418),data=get<uintptr_t>(base+0x1e19c68),table=get<uintptr_t>(get<uintptr_t>(data+0xc8)+0x428);auto n=get<uint32_t>(table+4);
 if(!inventory||n<1||n>10000){event("invalid_jutsu_table");return;}
 // Skill definitions are immutable within this loaded table. One bounded
 // snapshot avoids thousands of ReadProcessMemory calls on every defeat.
 static uintptr_t cached_table=0;static uint32_t cached_count=0;
 static std::vector<std::pair<uint16_t,uint32_t>> skill_items;
 if(cached_table!=table||cached_count!=n){
  std::vector<unsigned char> rows(static_cast<size_t>(n)*0xdc);SIZE_T bytes=0;
  if(!ReadProcessMemory(GetCurrentProcess(),(void*)(table+8),rows.data(),rows.size(),&bytes)||bytes!=rows.size()){event("invalid_jutsu_rows");return;}
  skill_items.clear();skill_items.reserve(n);
  for(unsigned i=0;i<n;++i){uint16_t skill;uint32_t item;memcpy(&skill,rows.data()+i*0xdc,2);memcpy(&item,rows.data()+i*0xdc+0xa8,4);skill_items.emplace_back(skill,item);}
  std::stable_sort(skill_items.begin(),skill_items.end(),[](const auto& a,const auto& b){return a.first<b.first;});
  cached_table=table;cached_count=n;
 }
 struct Cap{uint16_t id;int count;};Cap caps[160]{};int cap_count=0;
 for(auto offset:{0x1cc138,0x1cc278})for(int i=0;i<80;++i){
  auto prepared=inventory+offset+i*4;auto skill=get<uint16_t>(prepared),count=get<uint16_t>(prepared+2);if(!skill||!count||count>1000)continue;
  auto match=std::lower_bound(skill_items.begin(),skill_items.end(),skill,[](const auto& row,uint16_t key){return row.first<key;});
  uint32_t id=match!=skill_items.end()&&match->first==skill?match->second:0;
  if(!id||id>65535)continue;int j=0;for(;j<cap_count;++j)if(caps[j].id==id)break;
  if(j==cap_count)caps[cap_count++]={static_cast<uint16_t>(id),0};caps[j].count+=count;
 }
 for(int i=0;i<200;++i){auto row=inventory+0x1131f0+i*0x88;auto id=get<uint16_t>(row);if(!id||get<uint32_t>(row+0x10)&(1u<<18))continue;
  for(int j=0;j<cap_count;++j)if(caps[j].id==id){auto before=get<uint16_t>(row+4);int cap=caps[j].count;if(cap>1000)break;int after=endless::refill(before,cap);
   if(after!=before){reinterpret_cast<void(__fastcall*)(uintptr_t,int)>(base+0xc4d030)(row,after);event("jutsu_refilled",id,before,after);}break;}
 }
}
static void heal_player_after_boss(){
 auto player=get<uintptr_t>(base+0x1e661d0),stats=get<uintptr_t>(player+0x270);
 if(get<int>(player)!=100||get<uintptr_t>(stats)!=player||get<int>(stats+0x10)==1)return;
 auto hp=get<int64_t>(stats+0x20),cap=get<int64_t>(stats+0x18);
 if(hp<=0||cap<=0||hp>=cap)return;
 // Native HP component only: do not refill Ki, anima, or Amrita gauge.
 reinterpret_cast<void(__fastcall*)(uintptr_t)>(base+0x7eb360)(stats+0x10);
 event("player_healed_after_boss",hp,get<int64_t>(stats+0x20),cap);
}
static void restore(uintptr_t m){if(saved_valid&&m==saved_owner+0x3470&&saved_owner==owner()){
 if(memcmp((void*)(m+(saved_floor-1)*12),last_written,sizeof last_written)==0){memcpy((void*)(m+(saved_floor-1)*12),saved,sizeof saved);event("selection_restored");}
 else event("selection_already_replaced_by_game");saved_valid=false;
}}
static bool choose(uintptr_t m){
 std::vector<uint32_t> next;
 if(infinite_mode()&&revenge_enabled&&revenge_pending&&std::find(pool.begin(),pool.end(),revenge_pending)!=pool.end()){
  auto recent=history;endless::remember(recent,revenge_pending,endless::repeat_window(pool.size()));
  next=endless::draw(pool,recent,2,endless::repeat_window(pool.size()),rng);next.insert(next.begin(),revenge_pending);
  event("revenge_reserved",revenge_pending);
 }else{revenge_pending=0;next=endless::draw(pool,history,3,endless::repeat_window(pool.size()),rng);}
 if(next.size()!=3){event("pool_exhausted");return false;}
 auto batch=endless::map_batch(next);if(!batch.valid){event("boss_batch_rejected");return false;}
 auto floor=get<int>(owner()+0x21b4);if(saved_valid&&saved_floor!=floor)restore(m);
 if(!saved_valid){saved_floor=floor;memcpy(saved,(void*)(m+(floor-1)*12),sizeof saved);saved_valid=true;saved_owner=owner();}
 boss_aliases=batch.aliases;
 memcpy((void*)(m+(floor-1)*12),batch.native.data(),12);memcpy(last_written,batch.native.data(),12);selected_floor=floor;event("selected",next[0],next[1],next[2]);
 for(const auto& a:boss_aliases)if(a.carrier)event("extra_boss_reserved",a.logical,a.carrier,a.to_character);
 return true;
}
static void reset_observation(){eye_realm_tick();memset(dojo_recovery_actors,0,sizeof dojo_recovery_actors);memset(eye_health,0,sizeof eye_health);memset(seen,0,sizeof seen);memset(defeated,0,sizeof defeated);prepared_prop_entry=0;encounter_boss=0;encounter_actor=0;}
static void lifecycle_tick(){
 // The Depths update stops running after a branch returns to the world map.
 // The common UI continues there, so overlays and stop requests still get serviced.
 auto o=owner();if(!o)return;auto m=o+0x3470;lightning_tick();
 if(stop_requested){restore_boss_name();restore(m);record_tick(m);stop_done=true;return;}
 static ULONGLONG left_since=0;
 const bool outside=entry_active&&!endless::native_floor_valid(session_mode,get<int>(o+0x21b4))&&get<int>(o+0x21b8)==0;
 if(outside){
  if(!left_since)left_since=GetTickCount64();
  if(GetTickCount64()-left_since>=2000){
   restore_boss_name();restore(m);session_mark(false);entry_active=false;armed=false;phase=0;
   companion_invited=false;event("infinite_session_left");left_since=0;
  }
 }else left_since=0;
 if(menu_suspended_visit&&get<int>(o+0x21b8)!=3)menu_suspended_visit=false;
 if(!valid(m))record_tick(m);
}
#include "entrance.hpp"
#include "settings.hpp"
static bool unload_old(uintptr_t m,bool require_dead=true){
 auto b=get<uintptr_t>(m+0x780),e=get<uintptr_t>(m+0x788);if(e-b!=3*0x38)return false;
 uint32_t assets[3]{};auto data=get<uintptr_t>(base+0x1e19c68),tables=get<uintptr_t>(data+0x38);
 for(int i=0;i<3;++i){auto eb=get<uintptr_t>(b+i*0x38+8),ee=get<uintptr_t>(b+i*0x38+16);if(ee-eb!=0x28)return false;
  auto actor=get<uintptr_t>(eb+8);if(actor&&require_dead){auto stats=get<uintptr_t>(actor+0x270);if(get<uintptr_t>(stats)!=actor||get<int>(stats+0x10)!=1)return false;}
  auto row=reinterpret_cast<uintptr_t(__fastcall*)(uintptr_t,int)>(base+0x68fd30)(tables,get<int>(eb));if(!row)return false;
  assets[i]=reinterpret_cast<uint32_t(__fastcall*)(uint32_t)>(base+0x971960)(get<uint32_t>(row));if(assets[i]<=100)return false;
 }
 for(auto asset:assets){event("unload_asset",asset);reinterpret_cast<void(__fastcall*)(uint32_t,uint32_t,bool)>(base+0x9887b0)(asset,asset,false);}
 return true;
}
static void observe(uintptr_t m){
 auto b=get<uintptr_t>(m+0x780),e=get<uintptr_t>(m+0x788);if(e-b!=3*0x38)return;
 for(int i=0;i<3;++i){auto g=b+i*0x38;if(get<int>(g)!=3)continue;auto eb=get<uintptr_t>(g+8);auto actor=get<uintptr_t>(eb+8);if(!actor)continue;auto stats=get<uintptr_t>(actor+0x270);if(get<uintptr_t>(stats)!=actor)continue;
  if(seen[i]!=actor){seen[i]=actor;auto id=endless::logical_id(boss_aliases,get<uint32_t>(eb+0x20));
   dojo_register_recovery(actor,get<int>(eb),id);
   if(get<int>(stats+0x10)==1){defeated[i]=true;if(retires_realm_on_death(id))eye_retire_realm(actor);}
   else{encounter_boss=id;encounter_actor=actor;if(revenge_pending==id)revenge_pending=0;endless::remember(history,id,10);save_history();event("boss_spawned",sets*3+i+1,id,get<int64_t>(stats+0x18));}
  }
  if(!defeated[i]&&get<int>(stats+0x10)==1){defeated[i]=true;auto id=endless::logical_id(boss_aliases,get<uint32_t>(eb+0x20));event("boss_defeated",sets*3+i+1,id);if(retires_realm_on_death(id))eye_retire_realm(actor);if(encounter_actor==actor){encounter_boss=0;encounter_actor=0;}if(infinite_mode()){record_kill();refill_jutsu();refill_medicine();heal_player_after_boss();}}
 }
}
static void __fastcall reserve(uintptr_t m){
 ++calls;
 session_resume();
 if(valid(m)&&!stop_requested){
  if(!get<uint8_t>(m+0x7c1))reinterpret_cast<void(__fastcall*)(uintptr_t)>(base+0x98ac00)(m);
  if(!expedition_mode()||needs_refresh||selected_floor!=get<int>(owner()+0x21b4))choose(m);
  phase=0;armed=false;needs_refresh=false;reset_observation();event("native_reservation");
 }
 original_reserve(m);--calls;
}
static void __fastcall reset(uintptr_t m){
 ++calls;if(valid(m)&&!stop_requested){observe(m);record_tick(m);}original_reset(m);
 if(valid(m)&&!stop_requested){needs_refresh=needs_refresh||infinite_mode();phase=0;armed=false;sets=0;reset_observation();event("native_reset_observed");}
 --calls;
}
static void __fastcall update(uintptr_t m,float dt){
#ifdef ENDLESS_PROFILE
 LARGE_INTEGER profile_begin,profile_native_begin,profile_native_end,profile_end;QueryPerformanceCounter(&profile_begin);
 uint64_t profile_before=profile_reads;
#endif
 ++calls;
 session_resume();
 if(!stop_requested)companion_tick();settings_tick();lightning_tick();
 if(stop_requested){restore_boss_name();restore(m);stop_done=true;original(m,dt);--calls;return;}
 if(valid(m)){
  if(pool_reload_event&&get<int>(m+0x798)<0&&get<uint8_t>(owner()+0x33e3)==0&&WaitForSingleObject(pool_reload_event,0)==WAIT_OBJECT_0){
   if(load_pool_settings()){needs_refresh=true;event("pool_reloaded_in_preparation",pool_preset,pool.size());}
   else event("pool_reload_rejected");
  }
  int started=get<int>(m+0x798);
  auto player=get<uintptr_t>(base+0x1e661d0),stats=get<uintptr_t>(player+0x270);bool player_dead=get<uintptr_t>(stats)==player&&get<int>(stats+0x10)==1;
  if(player_dead&&!player_was_dead){record_tick(m);if(infinite_mode()&&revenge_enabled&&encounter_boss){revenge_pending=encounter_boss;event("revenge_saved",revenge_pending);}}
  player_was_dead=player_dead;
  if(needs_refresh&&!settings_active&&started<0&&!player_dead&&get<uintptr_t>(stats)==player&&get<uint8_t>(owner()+0x33e3)==0){
   if(unload_old(m,false)&&choose(m)){
    original_reserve(m);reinterpret_cast<void(__fastcall*)(uintptr_t)>(base+0x9834f0)(m);
    put<uint8_t>(m+0x7c2,0);needs_refresh=false;phase=0;armed=false;reset_observation();event("prep_pool_refreshed",history.size());
   }
  }
  if(!armed&&started>=1&&started<=3){armed=true;event("armed",sets);}
  if(infinite_mode()&&armed&&phase==0&&get<uint8_t>(m+0x7c2)){
   if(max_sets>0&&sets>=max_sets){restore(m);armed=false;phase=9;event("bounded_loop_complete",sets);}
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
 }else if(armed||saved_valid){restore(m);armed=false;phase=0;event("left_test_floor");}
#ifdef ENDLESS_PROFILE
 QueryPerformanceCounter(&profile_native_begin);
#endif
 original(m,dt);
#ifdef ENDLESS_PROFILE
 QueryPerformanceCounter(&profile_native_end);
#endif
 eye_sync_health();eye_combat_tick(dt);if(valid(m))observe(m);eye_realm_tick();record_tick(m);boss_name_tick();--calls;
#ifdef ENDLESS_PROFILE
 QueryPerformanceCounter(&profile_end);static uint64_t sample_time=0,sample_reads=0,sample_count=0;
 if(valid(m)){sample_time+=profile_native_begin.QuadPart-profile_begin.QuadPart+profile_end.QuadPart-profile_native_end.QuadPart;sample_reads+=profile_reads-profile_before;
  if(++sample_count==600){LARGE_INTEGER freq;QueryPerformanceFrequency(&freq);event("profile_runtime",sample_time*1000000/freq.QuadPart/sample_count,sample_reads/sample_count,600);sample_time=sample_reads=sample_count=0;}}
#endif
}
static void poll_outside_floor(){
 // No native game calls on this worker. Scene-specific UI ticks can also stop
 // on the world map, so clear the shared overlay and persist the ended run here.
 auto o=owner();if(!o)return;
 if(!valid(o+0x3470))record_tick(o+0x3470);
 static ULONGLONG left_since=0;
 if(entry_active&&!endless::native_floor_valid(session_mode,get<int>(o+0x21b4))&&get<int>(o+0x21b8)==0){
  if(!left_since)left_since=GetTickCount64();
  if(GetTickCount64()-left_since>=2000){session_mark(false);entry_active=false;event("infinite_session_left");left_since=0;}
 }else left_since=0;
}
// Settings callbacks run on the owning game UI thread. A negotiated party
// changes its battle protocol together at the next lobby, never on one peer.
extern "C" __declspec(dllexport) BOOL WINAPI NMF_MapReloadAllowed(){
#ifdef ENDLESS_UNIFIED
 return framework_ready&&!coop_public_bound&&!coop_public_ready&&!coop_raw_online();
#else
 return TRUE;
#endif
}
extern "C" __declspec(dllexport) int WINAPI NMF_ApplySetting(const char* key,int value){
 if(!key||strcmp(key,"Enabled")||value<0||value>1||!framework_ready||stop_requested)return 0;
#ifdef ENDLESS_UNIFIED
 if(coop_public_ready||coop_public_bound)return -2;
#endif
 if(value&&menu_suspended_visit){
  menu_suspended_visit=false;auto o=owner();
  if(o&&endless::native_floor_valid(session_mode,get<int>(o+0x21b4))&&get<int>(o+0x1d40)==0&&get<int>(o+0x21b8)==3){
   entry_active=true;needs_refresh=true;session_mark(true);record_enter(infinite_mode());
  }
 }
 if(!value&&entry_active){
  menu_suspended_visit=get<int>(owner()+0x21b8)==3;
  // Preserve the native reservation and identity of already-loaded enemies.
  // They finish through the game's usual three-boss mission flow.
  release_lightning();restore_boss_name();record_enter(false);
  if(label_state)InterlockedExchange(&label_state->records_visible,0);
  session_mark(false);entry_active=false;settings_active=settings_pending=false;
  companion_invited=companion_forcing=false;armed=false;phase=0;
  // Restore the pool here, while the manager and its owner are still valid.
  restore(owner()+0x3470);
 }
 framework_enabled=value!=0;
 event("framework_enabled_changed",value);
 return 1;
}
static DWORD WINAPI worker(void*){
 wchar_t module_path[32768];GetModuleFileNameW(nullptr,module_path,32768);
 auto last=wcsrchr(module_path,L'\\');if(!last)return 0;*last=0;
 std::wstring framework_config=std::wstring(module_path)+L"\\NiohModMenu\\Config\\endless-depths.ini";
 framework_enabled=GetPrivateProfileIntW(L"Settings",L"Enabled",1,framework_config.c_str())!=0;
 wchar_t lock_name[120];swprintf(lock_name,120,L"Local\\EndlessDepths.Runtime.Lock.%lu",GetCurrentProcessId());
 auto runtime_lock=CreateMutexW(nullptr,FALSE,lock_name);if(!runtime_lock||GetLastError()==ERROR_ALREADY_EXISTS){if(runtime_lock)CloseHandle(runtime_lock);return 0;}
 struct CloseRuntimeLock{HANDLE handle;~CloseRuntimeLock(){CloseHandle(handle);}} close_runtime_lock{runtime_lock};
 base=(uintptr_t)GetModuleHandleW(nullptr);GetModuleFileNameW(module,directory,32768);auto slash=wcsrchr(directory,L'\\');if(!slash)return 0;*slash=0;
 wchar_t path[32768];swprintf(path,32768,L"%ls\\endless-events.ndjson",directory);log_file=_wfopen(path,L"wb");rng.seed(static_cast<uint32_t>(GetTickCount64()));
 const unsigned char expected[]={0x40,0x57,0x48,0x83,0xec,0x50,0x83,0xb9,0x98,0x07,0,0,0};
 if(memcmp((void*)(base+0x98bcd0),expected,sizeof expected)){event("signature_rejected");return 0;}
 if(!native_signatures_match())return 0;
 if(!owner()||get<int>(owner()+0x1d40)!=0){event("requires_offline_game");return 0;}
 auto data=get<uintptr_t>(base+0x1e19c68),d=get<uintptr_t>(data+0x1b0),table=get<uintptr_t>(d+0x428);if(get<uint32_t>(table+4)!=41){event("unknown_boss_table");return 0;}
 swprintf(path,32768,L"%ls\\history.txt",directory);if(auto f=_wfopen(path,L"rb")){unsigned id;while(fscanf(f,"%u",&id)==1)endless::remember(history,id,10);fclose(f);}
 swprintf(path,32768,L"%ls\\EndlessDepths.ini",directory);
 max_sets=GetPrivateProfileIntW(L"Mode",L"MaxExtraSets",0,path);supplies=GetPrivateProfileIntW(L"Mode",L"RefillJutsu",1,path)!=0;block_loot=GetPrivateProfileIntW(L"Mode",L"BlockLoot",1,path)!=0;
 revenge_enabled=GetPrivateProfileIntW(L"Mode",L"Revenge",0,path)!=0;
 if(!load_pool_settings()){event("invalid_saved_pool");return 0;}
 init_boss_names();
 wchar_t resume_name[120];swprintf(resume_name,120,L"Local\\EndlessDepths.Resume.%lu",GetCurrentProcessId());auto resume=OpenEventW(SYNCHRONIZE,FALSE,resume_name);if(resume){if(WaitForSingleObject(resume,0)==WAIT_OBJECT_0&&get<int>(owner()+0x21b4)==134){entry_active=true;event("infinite_session_resumed",134);}CloseHandle(resume);}
 HMODULE pinned;GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,(LPCWSTR)&worker,&pinned);
 wchar_t name[120];swprintf(name,120,L"Local\\EndlessDepths.Runtime.Stop.%lu",GetCurrentProcessId());auto stop=CreateEventW(nullptr,TRUE,FALSE,name);
 if(!stop||MH_Initialize()!=MH_OK||MH_CreateHook((void*)(base+0x98bcd0),(void*)&update,(void**)&original)!=MH_OK||MH_CreateHook((void*)(base+0x96b8c0),(void*)&reserve,(void**)&original_reserve)!=MH_OK||MH_CreateHook((void*)(base+0x9886d0),(void*)&reset,(void**)&original_reset)!=MH_OK||MH_CreateHook((void*)(base+0x1095eb0),(void*)&drop_items,(void**)&original_items)!=MH_OK||MH_CreateHook((void*)(base+0x9913d0),(void*)&spawn_group,(void**)&original_spawn)!=MH_OK||MH_CreateHook((void*)(base+0x980ab0),(void*)&exists_type,(void**)&original_exists_type)!=MH_OK||MH_CreateHook((void*)(base+0x1132a20),(void*)&model_gadget,(void**)&original_model_gadget)!=MH_OK||MH_CreateHook((void*)(base+0x9dd630),(void*)&door,(void**)&original_door)!=MH_OK||MH_CreateHook((void*)(base+0xd5e420),(void*)&entry_init,(void**)&original_entry_init)!=MH_OK||MH_CreateHook((void*)(base+0xd663d0),(void*)&entry_format,(void**)&original_entry_format)!=MH_OK||MH_CreateHook((void*)(base+0xd8d060),(void*)&entry_start,(void**)&original_entry_start)!=MH_OK||MH_CreateHook((void*)(base+0x995260),(void*)&world_request,(void**)&original_world_request)!=MH_OK||MH_CreateHook((void*)(base+0x981a50),(void*)&world_ready,(void**)&original_world_ready)!=MH_OK||MH_CreateHook((void*)(base+0xc91e90),(void*)&upgrade_open,(void**)&original_upgrade_open)!=MH_OK||MH_CreateHook((void*)(base+0x971960),(void*)&resolve_character,(void**)&original_resolve_character)!=MH_OK||MH_CreateHook((void*)(base+0x9fdc00),(void*)&script_menu_open,(void**)&original_script_menu_open)!=MH_OK||MH_CreateHook((void*)(base+0xa017f0),(void*)&follow_voice,(void**)&original_follow_voice)!=MH_OK||MH_CreateHook((void*)(base+0x68fd30),(void*)&placement_lookup,(void**)&original_placement_lookup)!=MH_OK||MH_CreateHook((void*)(base+0x96c970),(void*)&create_placement,(void**)&original_create_placement)!=MH_OK||MH_CreateHook((void*)(base+0x985930),(void*)&pick_npc,(void**)&original_pick_npc)!=MH_OK||MH_CreateHook((void*)(base+0x96dfa0),(void*)&reserve_npc,(void**)&original_reserve_npc)!=MH_OK||MH_CreateHook((void*)(base+0x96dc30),(void*)&create_npc,(void**)&original_create_npc)!=MH_OK||MH_CreateHook((void*)(base+0x9cd310),(void*)&interaction_player,(void**)&original_interaction_player)!=MH_OK||MH_CreateHook((void*)(base+0xa01710),(void*)&companion_voice,(void**)&original_companion_voice)!=MH_OK||MH_CreateHook((void*)(base+0x66ddd0),(void*)&ai_value,(void**)&original_ai_value)!=MH_OK||MH_CreateHook((void*)(base+0x848420),(void*)&recalculate_stats,(void**)&original_recalculate_stats)!=MH_OK||MH_CreateHook((void*)(base+0xf31df0),(void*)&common_window_tick,(void**)&original_common_window_tick)!=MH_OK||MH_CreateHook((void*)(base+0x8bb870),(void*)&motion_speed,(void**)&original_motion_speed)!=MH_OK||MH_CreateHook((void*)(base+0x8662c0),(void*)&begin_motion,(void**)&original_begin_motion)!=MH_OK||MH_CreateHook((void*)(base+0x1152330),(void*)&invitation_text,(void**)&original_invitation_text)!=MH_OK||MH_CreateHook((void*)(base+0xeeda60),(void*)&common_window_open,(void**)&original_common_window_open)!=MH_OK||MH_CreateHook((void*)(base+0x96e370),(void*)&prepare_world,(void**)&original_prepare_world)!=MH_OK||MH_CreateHook((void*)(base+0x8a5e40),(void*)&return_request,(void**)&original_return_request)!=MH_OK||MH_CreateHook((void*)(base+0x8141b0),(void*)&dojo_ki_update,(void**)&original_dojo_ki_update)!=MH_OK||MH_CreateHook((void*)(base+0x97b130),(void*)&realm_scene_mode,(void**)&original_realm_scene_mode)!=MH_OK||MH_EnableHook(MH_ALL_HOOKS)!=MH_OK){event("hook_failed");return 0;}
 swprintf(name,120,L"Local\\EndlessDepths.PoolReload.%lu",GetCurrentProcessId());pool_reload_event=CreateEventW(nullptr,FALSE,FALSE,name);
 framework_ready=true;start_overlays();event("endless_runtime_active",max_sets,pool.size(),10);while(WaitForSingleObject(stop,50)==WAIT_TIMEOUT){poll_outside_floor();}
 stop_requested=true;if(!valid(owner()+0x3470))stop_done=true;while(!stop_done)Sleep(10);MH_DisableHook(MH_ALL_HOOKS);while(calls.load())Sleep(5);close_boss_names();event("stopped");fclose(log_file);if(pool_reload_event)CloseHandle(pool_reload_event);CloseHandle(stop);return 0;
}
BOOL WINAPI DllMain(HINSTANCE h,DWORD why,LPVOID){if(why==DLL_PROCESS_ATTACH){module=h;DisableThreadLibraryCalls(h);auto t=CreateThread(nullptr,0,worker,nullptr,0,nullptr);if(t)CloseHandle(t);}return TRUE;}

