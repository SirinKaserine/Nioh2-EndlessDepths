// Included by the isolated battle build, after the existing native helpers.
#include "battle_session.hpp"
#include "native_battle_bindings.hpp"
#include "steam_transport.hpp"
#include "native_party.hpp"
#include "native_retry.hpp"
#include "display_rules.hpp"
#include "../../Source/hud_counter_rules.hpp"
#include "fingerprint.hpp"
#include <bcrypt.h>
static endless::coop::SteamTransport coop_transport;
static std::array<uint8_t,32> coop_digest{};
static bool coop_transport_ready=false,coop_halted=false;
static std::array<uint32_t,3> coop_selection{};
struct CoopNativeAdapter {
 bool continuation=false,load_requested=false,native_failure=false,first_drop=false;
 uint32_t current_round=0,current_batch=0;
 uint64_t next_batch_after=0;
 endless::coop::NativeRetryGate retry_gate;
 endless::VisitCounter visit;
 endless::coop::VisitBoundary visit_boundary;
 bool room_floor()const{
#ifdef ENDLESS_UNIFIED
  if(!coop_online()||!coop_public_ready)return false;
#endif
  return entry_active&&get<int>(owner()+0x21b4)==134&&get<int>(owner()+0x21b8)==3&&get<uint8_t>(owner()+0x2040);
 }
 void connected(bool host,unsigned members){
  coop_authority=host;coop_public_ready=1;
#ifdef ENDLESS_UNIFIED
  entry_active=endless::coop::arm_from_lobby(true,get<int>(owner()+0x21b8));
  if(entry_active){boss_aliases={};memset(last_written,0,sizeof last_written);reset_observation();}
  if(!entry_active)event("coop_handshake_after_mission_start");
#else
  entry_active=true;
#endif
  event("coop_battle_connected",host,members);
 }
 endless::coop::AccountRecord account_record(){return {coop_account_id,coop_account_best.load(),coop_account_runs.load()};}
 void account_update(const endless::coop::AccountRecord& r){coop_receive_account(r);}
 void round_complete(uint32_t round){event("coop_round_completed",round,coop_account_best.load(),coop_account_runs.load());}
 void latency(uint64_t id,unsigned ms){for(unsigned i=0;i<3;++i)if(coop_accounts[i].steam==id){coop_account_rtt[i]=ms;break;}}
 void rejected(unsigned kind){event("coop_battle_packet_rejected",kind);}
 void send_failed(uint64_t id){event("coop_battle_send_failed",id);}
 void halt(const char* reason){coop_halted=true;coop_public_halted=1;event(reason);}
 uintptr_t actor(unsigned ordinal)const{
  if(!room_floor()||ordinal<1||ordinal>3)return 0;
  auto m=owner()+0x3470,b=get<uintptr_t>(m+0x780),e=get<uintptr_t>(m+0x788);
  if(!b||e-b!=3*0x38)return 0;
  auto group=b+(ordinal-1)*0x38,entry=get<uintptr_t>(group+8),end=get<uintptr_t>(group+16);
  if(get<int>(group)!=3||end-entry!=0x28)return 0;
  auto a=get<uintptr_t>(entry+8),s=get<uintptr_t>(a+0x270);
  return a&&get<uintptr_t>(s)==a?a:0;
 }
 bool can_prepare(){
  if(!room_floor()||coop_halted)return false;
  if(!current_batch)return get<int>(owner()+0x3470+0x798)<=0;
  if(GetTickCount64()<next_batch_after||!get<uint8_t>(owner()+0x3470+0x7c2))return false;
  for(unsigned i=1;i<=3;++i)if(!defeated(i))return false;return true;
 }
 unsigned guardian_opening(){return local_guardian_opening();}
 bool prepare(uint32_t round,uint32_t batch,const std::array<uint32_t,3>& ids,unsigned motion){
  if(!room_floor()||coop_halted)return false;
  coop_opening_motion=motion;
  auto mapped=endless::map_batch(std::vector<uint32_t>(ids.begin(),ids.end()));if(!mapped.valid){halt("coop_batch_mapping_failed");return false;}
  if(current_batch){for(unsigned i=1;i<=3;++i)if(!defeated(i))return false;}
  continuation=current_batch!=0;current_round=round;current_batch=batch;coop_selection=ids;
  load_requested=false;event("coop_batch_prepared",round,batch);event("coop_selected_bosses",ids[0],ids[1],ids[2]);return true;
 }
 void load(uint32_t,uint32_t){
  auto m=owner()+0x3470;
  if(!room_floor()||!unload_old(m,continuation)){halt("coop_old_models_not_released");return;}
  auto mapped=endless::map_batch(std::vector<uint32_t>(coop_selection.begin(),coop_selection.end()));
  if(!mapped.valid){halt("coop_load_mapping_failed");return;}
  restore(m);saved_floor=134;saved_owner=owner();memcpy(saved,(void*)(m+133*12),12);saved_valid=true;
  boss_aliases=mapped.aliases;memcpy(last_written,mapped.native.data(),12);memcpy((void*)(m+133*12),last_written,12);
  put<int>(m+0x798,-1);original_reserve(m);
  reinterpret_cast<void(*)(uintptr_t)>(base+0x9834f0)(m);
  put<int>(m+0x798,-1);put<uint8_t>(m+0x7c2,0);reset_observation();load_requested=true;
  event("coop_native_load_requested",current_round,current_batch);
 }
 bool loaded(uint32_t,uint32_t){
  if(!room_floor()||coop_halted||!load_requested)return false;
  auto m=owner()+0x3470;
  if(get<uintptr_t>(m+0x788)-get<uintptr_t>(m+0x780)!=3*0x38)return false;
  return endless::coop::NativeBattleBindings(base).assets_loaded();
 }
 void start(uint32_t,uint32_t,bool host){
  auto m=owner()+0x3470;put<uint8_t>(m+0x7c2,0);put<float>(m+0x7a0,0);
  // First batch retains the original jump trigger. Subsequent batches start
  // while the party is already in the arena. Guests use host Encounter packets.
  if(host&&(continuation||first_drop))put<int>(m+0x798,0);
  event("coop_native_batch_started",current_round,current_batch,host);
 }
 unsigned encounter(){for(unsigned i=3;i>=1;--i)if(actor(i))return i;return 0;}
 bool defeated(unsigned ordinal){auto a=actor(ordinal);return a&&get<int>(get<uintptr_t>(a+0x270)+0x10)==1;}
 void encounter_from_host(uint32_t,uint32_t,unsigned ordinal){
  auto m=owner()+0x3470,b=get<uintptr_t>(m+0x780),e=get<uintptr_t>(m+0x788);
  if(!room_floor()||!b||e-b!=3*0x38||ordinal<1||ordinal>3){halt("coop_spawn_layout_invalid");return;}
  auto group=b+(ordinal-1)*0x38;if(get<int>(group)==3)return;
  put<int>(group,2);spawn_group(m,group);put<int>(group,3);put<int>(m+0x798,ordinal);
  event("coop_native_guest_spawn",current_batch,ordinal);
 }
 void reward_local(uint32_t round,uint32_t kills){
  visit.confirm(round,kills); // Only validated, non-duplicate host kills reach here.
  if(kills%3==0)next_batch_after=GetTickCount64()+5000;
  unsigned ordinal=(kills-1)%3+1;
  if(retires_realm_on_death(coop_selection[ordinal-1])&&(ordinal==3||!actor(ordinal+1))){auto defeated_actor=actor(ordinal);if(defeated_actor)eye_retire_realm(defeated_actor);}
  refill_jutsu();refill_medicine();heal_player_after_boss();event("coop_local_reward",round,kills);
  coop_room_best=std::max(coop_room_best,kills);
  if(coop_authority&&kills%3==0&&!get<uint8_t>(owner()+0x2046)&&!get<uint8_t>(owner()+0x2042)){
   auto state=owner()+0x2040;int before=get<int>(state+0x14),maximum=get<int>(state+0x18);
   int amount=endless::coop::gauge_reward(before,maximum);
   if(amount){
    put<int>(state+0x14,before+amount);reinterpret_cast<void(*)()>(base+0xc97780)();
    reinterpret_cast<void(*)(int)>(base+0x10879f0)(amount);
    event("coop_gauge_reward",before,before+amount,maximum);
   }
  }
 }
 bool party_failed(){return native_failure;}
 void retry(uint32_t round){
  retry_gate.request(round);native_failure=false;
  event("coop_native_retry_requested",round);
 }
 void retry_tick(){
  if(coop_halted||stop_requested||!retry_gate.pending())return;
  auto o=owner(),state=o+0x2040;
  // Let the native 60-frame failure delay and game-over state transition run.
  // These are the same decision fields read at a64e65/a64e6c after failure.
  // The caller-scoped 982800 hook below enables its existing same-room path.
  if(retry_gate.select_retry(get<uint8_t>(state+2)!=0,get<uint8_t>(state)!=0)){
   put<uint8_t>(state+3,1);put<uint8_t>(state+4,0);
   put<uint8_t>(o+0x1d95,1);
  }
 }
 bool in_preparation(uint32_t round){
  if(round!=retry_gate.round||coop_halted)return false;
  if(retry_gate.complete)return true;
  auto o=owner(),state=o+0x2040,a=get<uintptr_t>(base+0x1e661d0),stats=get<uintptr_t>(a+0x270);
  bool alive=a&&get<uintptr_t>(stats)==a&&get<int>(stats+0x10)!=1&&get<int64_t>(stats+0x20)>0;
  // Native SetPosInitPos uses owner+d0. Check the actual local character, not
  // an arbitrary teammate slot, before acknowledging a reset to the host.
  // Guests have separate spawn offsets. The native pre-arena trigger, actual
  // reset callback, living local actor and negative manager cursor together
  // identify preparation without comparing a guest to the host's spawn point.
  bool near_spawn=get<uint8_t>(o+0x33e3)==0;
  bool upstairs=get<int>(o+0x21b4)==134&&get<int>(o+0x21b8)==3&&retry_gate.preparation(get<uint8_t>(state)!=0,get<uint8_t>(state+6)||get<uint8_t>(state+2),alive,near_spawn,get<int>(o+0x3470+0x798));
  if(!upstairs){
   static uint64_t logged=0;if(GetTickCount64()-logged>5000){logged=GetTickCount64();event("coop_retry_wait",get<int>(o+0x3470+0x798),get<uint32_t>(state),alive|(near_spawn?2:0)|(retry_gate.reset_seen?4:0));}
   return false;
  }
  auto maximum=get<int>(state+0x18),gauge=get<int>(state+0x14);
  if(!retry_gate.gauge_restored&&maximum>0&&maximum<=10000000&&gauge>=0&&gauge<=maximum){
   retry_gate.gauge_restored=true;
   // Every endpoint restores AFTER its own native reset (which halves the
   // gauge). Sending a host delta before a late guest resets loses half of it.
   // This is the retry barrier, not the kill reward; do not broadcast a delta.
   put<int>(state+0x14,maximum);reinterpret_cast<void(*)()>(base+0xc97780)();
   event("coop_retry_gauge_restored",gauge,maximum,coop_authority);
  }
  if(!retry_gate.acknowledge(upstairs,maximum>0&&get<int>(state+0x14)==maximum))return false;
  continuation=load_requested=native_failure=first_drop=false;current_round=round;current_batch=0;next_batch_after=0;
  reset_observation();event("coop_native_retry_upstairs",round);return true;
 }
};
static CoopNativeAdapter coop_native;
using CoopBattle=endless::coop::BattleSession<endless::coop::SteamTransport,CoopNativeAdapter>;
static std::unique_ptr<CoopBattle> coop_battle;
using CoopAllDead=bool(*)(uintptr_t);
static CoopAllDead coop_original_all_dead=nullptr;
static bool coop_all_dead(uintptr_t manager){
#ifdef ENDLESS_UNIFIED
 if(!coop_online())return coop_original_all_dead(manager);
#endif
 ++calls;bool result=valid(manager)&&!coop_halted&&!stop_requested?false:coop_original_all_dead(manager);--calls;return result;
}
using CoopExtraGroupRow=uintptr_t(*)(uintptr_t,int);
static CoopExtraGroupRow coop_original_extra_group_row=nullptr;
static uintptr_t coop_extra_group_row(uintptr_t table,int key){
 ++calls;
 // Only the post-boss lookup in BuildMugenBossGroups. Its existing null-row
 // branch skips extra Expeditions groups without changing native party mode,
 // member count, stat compensation or unrelated calls to this table.
 auto caller=reinterpret_cast<uintptr_t>(__builtin_return_address(0));
 auto result=caller==base+0x98a7a3&&coop_native.room_floor()&&!coop_halted&&!stop_requested
  ?uintptr_t(0):coop_original_extra_group_row(table,key);
 --calls;return result;
}
using CoopRetryAllowed=bool(*)(uintptr_t);
static CoopRetryAllowed coop_original_retry_allowed=nullptr;
static bool coop_retry_allowed(uintptr_t o){
 ++calls;auto caller=reinterpret_cast<uintptr_t>(__builtin_return_address(0));
 // Only the final game-over decision; the earlier inventory-penalty query
 // and every unrelated call retain their original behaviour.
 bool result=caller==base+0xa64f12&&o==owner()&&valid(o+0x3470)&&!coop_halted&&!stop_requested&&coop_native.retry_gate.allow_native_branch()
  ?true:coop_original_retry_allowed(o);--calls;return result;
}
using CoopNativeRetry=void(*)(uintptr_t);
static CoopNativeRetry coop_original_native_retry=nullptr;
static void coop_native_retry(uintptr_t o){
 ++calls;bool scoped=o==owner()&&valid(o+0x3470)&&!coop_halted&&!stop_requested&&coop_native.retry_gate.pending();
 // Original native game-over flow calls this exactly once. It handles the
 // network restart notification, player reset and destruction of rescue UI.
 // Calling it ourselves on receipt of Retry would cause a double reset.
 coop_original_native_retry(o);
 if(scoped){coop_native.retry_gate.native_reset();event("coop_native_retry_executed",coop_native.retry_gate.round);}
 --calls;
}
using CoopTokoyoTick=void(*)(uintptr_t,float);
static CoopTokoyoTick coop_original_tokoyo_tick=nullptr;
static void coop_tokoyo_tick(uintptr_t state,float dt){
 ++calls;bool before=get<uint8_t>(state+6)!=0;
 coop_original_tokoyo_tick(state,dt);
 // 9ae8ee commits terminal failure only after the native rescue/gauge rules.
 // 9ae92a publishes final failure after its native delay. The user captures
 // confirm +6 changes only after the native party-failure rules commit.
 if(!before&&get<uint8_t>(state+6)&&state==owner()+0x2040&&valid(owner()+0x3470)&&coop_authority){
  coop_native.native_failure=true;event("coop_native_party_failure_committed");
 }
 coop_tick();
 --calls;
}
#ifdef ENDLESS_UNIFIED
#include "lobby_labels.hpp"
#endif
using CoopLobbyTick=void(*)(uintptr_t,uintptr_t);
static CoopLobbyTick coop_original_lobby_tick=nullptr;
static void coop_lobby_tick(uintptr_t menu,uintptr_t context){
 ++calls;coop_original_lobby_tick(menu,context);coop_tick();
#ifdef ENDLESS_UNIFIED
 coop_labels_tick(menu);
#endif
 --calls;
}
static uint64_t coop_lobby=0,coop_poll_at=0,coop_party_at=0;
static std::vector<uint64_t> coop_peers,coop_roster;
static endless::coop::RoomView coop_bound_room;
#ifdef ENDLESS_UNIFIED
static bool coop_try_transport(){
 if(coop_transport_ready)return true;
 coop_transport_ready=coop_transport.initialize();
 if(coop_transport_ready){coop_account_init(coop_transport.self);start_overlay(L"CoopDisplay.exe");event("coop_steam_late_ready");}
 return coop_transport_ready;
}
static endless::coop::RoomView coop_guest_lobby;
static bool coop_probe_guest_lobby(uint64_t now){
 static uint64_t next_probe=0;
 if(now<next_probe)return false;
 next_probe=now+1000;
 const int state=get<int>(base+0x1cef8f8);
 const bool candidate=endless::coop::guest_lobby_state(state)&&get<int>(owner()+0x21b8)==0;
 coop_guest_lobby={};
 if(candidate){
  auto lobby=endless::coop::read_lobby_identity(base,coop_read_native);
  if(lobby&&coop_try_transport())coop_guest_lobby=coop_transport.room(lobby);
 }
 // room() validates both our own SteamID and the owner's in a stable roster.
 coop_verified_guest_lobby.store(coop_guest_lobby.known&&coop_guest_lobby.roster.size()>=2,std::memory_order_relaxed);
 return candidate;
}
#endif
static void coop_clear_binding(bool clear_room_records){
 if(coop_battle){coop_battle->fail("coop_visit_left",false);coop_battle.reset();}
 release_lightning();restore(owner()+0x3470);restore_boss_name();entry_active=false;
 reset_observation();boss_aliases={};memset(last_written,0,sizeof last_written);
 coop_native=CoopNativeAdapter{};coop_halted=false;coop_public_halted=0;coop_public_ready=0;
 coop_public_phase=0;coop_public_round=0;coop_public_batch=0;coop_public_kills=0;
 coop_public_boss0=coop_public_boss1=coop_public_boss2=0;
 memset(coop_account_rtt,0,sizeof coop_account_rtt);
 if(clear_room_records){memset(coop_accounts,0,sizeof coop_accounts);coop_room_best=0;}
 if(coop_display)coop_display->visible=0;
 coop_party_at=0;
}
static void coop_publish_display(){
 if(!coop_display)return;
 InterlockedIncrement(&coop_display->sequence);
 auto world=get<int>(owner()+0x21b8);
 coop_display->visible=(world==0&&coop_public_ready)||(entry_active&&get<int>(owner()+0x21b4)==134&&(world==1||world==3));
 coop_display->phase=coop_public_phase;coop_display->round=coop_public_round;coop_display->kills=coop_public_kills;
 coop_display->room_best=coop_room_best;coop_display->members=coop_public_members;coop_display->halted=coop_halted;
 coop_display->encounter=0;
 coop_display->session_total=coop_native.visit.total;
 coop_display->in_depth=coop_native.visit.inside&&(world==1||world==3);
 if(coop_battle){const auto& s=coop_battle->state();
  coop_display->encounter=endless::coop::active_ordinal(unsigned(s.phase),s.batch,s.encounter,s.batch_kills);
 }
 for(int i=0;i<3;++i){
  const auto& r=coop_accounts[i];
  if(coop_display->steam[i]!=r.steam){
   coop_display->names[i][0]=0;auto name=r.steam?coop_transport.persona(r.steam):nullptr;
   if(name)MultiByteToWideChar(CP_UTF8,0,name,-1,coop_display->names[i],63);
   if(r.steam&&!coop_display->names[i][0])swprintf(coop_display->names[i],64,L"Steam %llu",(unsigned long long)r.steam);
   // Steam display names are data, never formatting directives or new lines.
   for(auto& c:coop_display->names[i])if(c&&c<32)c=L' ';
  }
  coop_display->steam[i]=r.steam;coop_display->best[i]=r.best;coop_display->runs[i]=r.runs;coop_display->rtt[i]=coop_account_rtt[i];
 }
 InterlockedIncrement(&coop_display->sequence);
}
static void coop_sample_enemies(){
#ifdef ENDLESS_UNIFIED
 if(!coop_diagnostics)return;
#endif
 if(!coop_native.room_floor()||!log_file)return;
 endless::coop::NativeGroups groups;
 auto result=endless::coop::read_native_groups(owner()+0x3470,[](uintptr_t p,void* v,size_t n){SIZE_T got=0;return ReadProcessMemory(GetCurrentProcess(),(void*)p,v,n,&got)&&got==n;},groups);
 if(result!=endless::coop::GroupRead::Ok){event("coop_sample_layout_unavailable",unsigned(result));return;}
 for(unsigned i=0;i<groups.entry_count;++i){
  auto actor=groups.entries[i].actor,stats=get<uintptr_t>(actor+0x270),row=get<uintptr_t>(actor+0x1688);
  if(!actor||!row||get<uintptr_t>(stats)!=actor||get<int>(stats+0x10)==1)continue;
  float hp_factor=1,ki_factor=1;bool factors=endless::coop::NativeBattleBindings(base).compensation(stats,hp_factor,ki_factor);
  char line[1024];snprintf(line,sizeof line,"{\"tick\":%llu,\"event\":\"native_actor\",\"placement\":%u,\"character\":%u,\"logical\":%u,\"hp\":%lld,\"hp_current\":%lld,\"ki\":%.3f,\"others_arg\":%u,\"special_arg\":%u,\"hp_factor\":%.6f,\"ki_factor\":%.6f,\"factor_valid\":%s}\n",
   (unsigned long long)GetTickCount64(),groups.entries[i].placement,get<uint32_t>(row),endless::logical_id(boss_aliases,groups.entries[i].native_id),(long long)get<int64_t>(stats+0x18),(long long)get<int64_t>(stats+0x20),double(get<float>(stats+0x4c)),get<uint8_t>(stats+0x1839),get<uint8_t>(stats+0x183b),double(hp_factor),double(ki_factor),factors?"true":"false");
#ifdef ENDLESS_UNIFIED
  runtime_log_line(line);
  snprintf(line,sizeof line,"{\"tick\":%llu,\"event\":\"native_actor_motion\",\"logical\":%u,\"ki_current\":%.3f,\"action\":%d,\"native_owner\":%s,\"x\":%.3f,\"y\":%.3f,\"z\":%.3f}\n",
   (unsigned long long)GetTickCount64(),endless::logical_id(boss_aliases,groups.entries[i].native_id),double(get<float>(stats+0x48)),eye_action(actor),coop_simulates_actor(actor)?"true":"false",double(get<float>(actor+0xf0)),double(get<float>(actor+0xf4)),double(get<float>(actor+0xf8)));
  runtime_log_line(line);
#else
  fputs(line,log_file);fflush(log_file);
#endif
 }
}
static bool coop_native_can_update(){
 if(coop_halted){
  auto o=owner();if(!o)return true;
  return endless::coop::release_native_after_halt(get<int>(o+0x21b8),get<uint8_t>(o+0x33e3)!=0,get<uint8_t>(o+0x2042)!=0,get<uint8_t>(o+0x2046)!=0);
 }
 if(!coop_battle||!coop_battle->ready()||!coop_authority)return false;
 auto phase=coop_battle->state().phase;
 // The third Kill moves the protocol to Idle before the native manager has
 // necessarily published batch_done. Let the old batch finish that update.
 return phase==endless::coop::Phase::Fighting||(phase==endless::coop::Phase::Idle&&coop_native.current_batch);
}
static void coop_tick(){
#ifdef ENDLESS_UNIFIED
 if(stop_requested||!framework_enabled)return;
 auto mode_now=GetTickCount64();
 // Guest lobby states 6/7 have role=0 and expedition=0. Discover the actual
 // Steam roster BEFORE the solo/online split so that both parties can say Hello.
 bool sampled_guest=coop_probe_guest_lobby(mode_now);
 using Route=endless::coop::DepartureHandoff::Route;
 const bool was_waiting=coop_departure.waiting;
 const auto route=coop_departure.update(coop_raw_online(),coop_has_authorized_visit(),mode_now);
 if(!was_waiting&&route==Route::Waiting)
  event("coop_departure_wait",get<int>(base+0x1cef8f8),get<int>(owner()+0x21b8),get<int>(owner()+0x21b4));
 if(was_waiting&&route!=Route::Waiting)
  event(route==Route::Online?"coop_departure_resumed":"coop_departure_offline",mode_now-coop_departure.since);
 const bool online=route!=Route::Offline;
 unified_mode_tick(online);
 // Publish real native mode/scene even when no Mod handshake has started.
 // This used to sit behind coop_online(), leaving a false all-zero status.
 static uint64_t mode_at=0;
 if(mode_now-mode_at>=100||coop_public_network_context!=int(online)){
  mode_at=mode_now;auto mode_owner=owner();
  coop_public_network=get<int>(base+0x1cef8f8);coop_public_role=get<int>(mode_owner+0x1d40);
  coop_public_expedition=get<uint8_t>(mode_owner+0x2040);coop_public_network_context=online;
  coop_public_armed=online&&entry_active&&!coop_halted;
  coop_public_world=get<int>(mode_owner+0x21b8);coop_public_floor=get<int>(mode_owner+0x21b4);
  coop_public_stop_allowed=coop_public_world.load()==0;
 }
 // Do not rebind the room, advance the encounter or emit Abort on this frame.
 if(!online||route==Route::Waiting)return;
#endif
 if(stop_requested)return;
#ifdef ENDLESS_UNIFIED
 if(!coop_transport_ready){
  // Steam may initialize after the game's native tables. Retry in the lobby,
  // never perform helper/account initialization in the middle of a battle.
  static uint64_t next_attempt=0;auto attempt=GetTickCount64();
  if(get<int>(owner()+0x21b8)!=0||attempt<next_attempt)return;next_attempt=attempt+1000;
  coop_try_transport();
 }
#endif
 if(!coop_transport_ready)return;
 static bool inside=false;if(inside)return;inside=true;
 auto world=get<int>(owner()+0x21b8);
 if(coop_native.visit_boundary.update(entry_active&&get<int>(owner()+0x21b4)==134,world)){
  // The same Steam lobby may survive leaving a mission. Retire its old
  // round/batch/nonce before the next visit; both endpoints re-handshake.
  coop_clear_binding(false);event("coop_visit_reset_in_lobby");
 }
#ifdef ENDLESS_UNIFIED
 if(!coop_halted&&endless::coop::arm_from_lobby(coop_public_ready,world))entry_active=true;
#endif
 coop_native.visit.set_inside(entry_active&&get<int>(owner()+0x21b4)==134&&world>=1&&world<=4);
 auto now=GetTickCount64();
 if(coop_native.room_floor()&&coop_native.current_batch<=1&&get<int>(owner()+0x3470+0x798)>=0)coop_native.first_drop=true;
 if(now-coop_party_at>=1000
#ifdef ENDLESS_UNIFIED
    ||sampled_guest
#endif
 ){
  coop_party_at=now;
  auto party=endless::coop::read_native_party(base,[](uintptr_t p,void* v,size_t size){SIZE_T n=0;return ReadProcessMemory(GetCurrentProcess(),(void*)p,v,size,&n)&&n==size;});
  auto observed=
#ifdef ENDLESS_UNIFIED
    sampled_guest?coop_guest_lobby:
#endif
    coop_transport.room(party.lobby);
  if(!observed.known&&party.stable&&party.table_readable&&party.network_state==14&&party.peers.size()==party.active_players){
   std::vector<uint64_t> ids;for(const auto& p:party.peers)ids.push_back(p.steam);
   observed=endless::coop::room_view(party.lobby,party.host,coop_transport.self,std::move(ids));
  }
  const auto action=endless::coop::room_action(observed,coop_bound_room,bool(coop_battle),world==0);
  if(action==endless::coop::RoomAction::Halt){
   // Do not un-scope the live custom encounter or adopt a new authority in
   // the arena. Keep the spawn controller stopped until everyone leaves.
   if(coop_battle&&!coop_battle->failed())coop_battle->fail("coop_party_changed_in_mission");
  }else if(action==endless::coop::RoomAction::Clear){
   if(coop_battle)coop_clear_binding(true);coop_public_ready=0;
  }else if(action==endless::coop::RoomAction::Bind){
   bool same_party=endless::coop::same_room(observed,coop_bound_room);
   coop_clear_binding(!same_party);coop_party_at=now;
   bool host=observed.host==coop_transport.self;auto roster=observed.roster;
   auto peers=host?roster:std::vector<uint64_t>{observed.host};
   if(host)peers.erase(std::remove(peers.begin(),peers.end(),coop_transport.self),peers.end());
   uint64_t nonce=0;if(BCryptGenRandom(nullptr,(PUCHAR)&nonce,sizeof nonce,BCRYPT_USE_SYSTEM_PREFERRED_RNG)>=0&&nonce){
    coop_bound_room=observed;coop_lobby=observed.lobby;coop_peers=peers;coop_roster=roster;coop_authority=host;
    // Include the complete room roster on guests too. A third member joining
    // in the lobby resets everyone; stale two-person Hello packets cannot
    // bind a new session to an old nonce before that guest notices the change.
    endless::coop::Sha256 scope;scope.add(coop_digest.data(),coop_digest.size());
    for(auto id:roster){unsigned char bytes[8];for(int i=0;i<8;++i)bytes[i]=uint8_t(id>>(8*i));scope.add(bytes,sizeof bytes);}
    auto room_digest=scope.finish();
    if(scope.ok){
     coop_battle=std::make_unique<CoopBattle>(coop_transport,coop_native,host,nonce,room_digest,peers,now);
     event("coop_lobby_peer_bound",host,roster.size(),party.network_state);
    }
   }
  }
  if(observed.known){coop_public_host=observed.host==coop_transport.self;coop_public_members=int(observed.roster.size());}
  else if(!coop_battle)coop_public_members=int(party.active_players);
  coop_public_world=get<int>(owner()+0x21b8);coop_public_floor=get<int>(owner()+0x21b4);
  coop_public_stop_allowed=coop_public_world.load()==0;
  if(coop_battle){const auto& state=coop_battle->state();coop_public_phase=int(state.phase);coop_public_round=state.round;coop_public_batch=state.batch;coop_public_kills=state.kills;coop_public_boss0=state.bosses[0];coop_public_boss1=state.bosses[1];coop_public_boss2=state.bosses[2];}
  static uint64_t sampled_at=0;if(now-sampled_at>=2000){sampled_at=now;coop_sample_enemies();}
 }
 // Poll bounded control traffic once per native frame at most. Actor movement
 // still belongs to native replication, never a second mod position stream.
 if(coop_battle&&now-coop_poll_at>=16){coop_poll_at=now;coop_battle->tick(now);if(coop_halted&&!coop_battle->failed())coop_battle->fail("coop_native_halted");}
 static uint64_t display_at=0;
 if(now-display_at>=100){
  display_at=now;
#ifdef ENDLESS_UNIFIED
  if(coop_diagnostics){
   auto counts=coop_battle?coop_battle->handshake_counts():std::array<uint32_t,3>{};
   coop_public_bound=bool(coop_battle);coop_public_hello_sent=counts[0];
   coop_public_hello_received=counts[1];coop_public_hello_mismatches=counts[2];
  }
#endif
  if(coop_battle){const auto& state=coop_battle->state();coop_public_phase=int(state.phase);coop_public_round=state.round;coop_public_batch=state.batch;coop_public_kills=state.kills;coop_public_boss0=state.bosses[0];coop_public_boss1=state.bosses[1];coop_public_boss2=state.bosses[2];}
  coop_publish_display();
 }
 coop_native.retry_tick();
 inside=false;
}
