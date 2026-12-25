#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <bcrypt.h>
#include <cstdio>
#include <memory>
#include <filesystem>
#include <random>
#include <atomic>
#include "steam_transport.hpp"
#include "fingerprint.hpp"
#include "native_scaling.hpp"
#include "rehearsal.hpp"
#include "native_party.hpp"
#include "native_groups.hpp"
using namespace endless::coop;
static HMODULE module;static uintptr_t base;static FILE* log_file;
static std::atomic<bool> worker_running{false};
template<class T>static T read(uintptr_t address){T value{};SIZE_T got=0;if(address>=65536)ReadProcessMemory(GetCurrentProcess(),(void*)address,&value,sizeof(value),&got);return got==sizeof(value)?value:T{};}
static void log(const char* event,uint64_t a=0,uint64_t b=0,uint64_t c=0){
 if(log_file){std::fprintf(log_file,"{\"tick\":%llu,\"event\":\"%s\",\"a\":%llu,\"b\":%llu,\"c\":%llu}\n",(unsigned long long)GetTickCount64(),event,(unsigned long long)a,(unsigned long long)b,(unsigned long long)c);std::fflush(log_file);}
}
static void actors(uintptr_t owner){
 if(!owner||!log_file)return;
 NativeGroups groups;
 auto result=read_native_groups(owner+0x3470,[](uintptr_t address,void* data,size_t size){SIZE_T got=0;return ReadProcessMemory(GetCurrentProcess(),(void*)address,data,size,&got)&&got==size;},groups);
 static unsigned previous_result=999,previous_count=999,previous_entries=999;
 if(unsigned(result)!=previous_result||groups.count!=previous_count||groups.entry_count!=previous_entries){
  log("native_group_layout",unsigned(result),groups.count,groups.entry_count);
  previous_result=unsigned(result);previous_count=groups.count;previous_entries=groups.entry_count;
 }
 if(result!=GroupRead::Ok)return;
 for(unsigned i=0;i<groups.count;++i)for(unsigned j=0;j<groups.groups[i].count;++j){
  const auto& item=groups.entries[groups.groups[i].first+j];
  auto entry=item.address,actor=item.actor,stats=read<uintptr_t>(actor+0x270),row=read<uintptr_t>(actor+0x1688);
  if(!actor||read<uintptr_t>(stats)!=actor||!row)continue;
  auto character=read<uint32_t>(row);auto others=read<uint8_t>(stats+0x1839),special=read<uint8_t>(stats+0x183b);
  auto alternate=read<int>(base+0x1f21c80)==1;
  std::fprintf(log_file,"{\"tick\":%llu,\"event\":\"native_actor\",\"slot\":%u,\"entry\":%u,\"group_state\":%d,\"group_count\":%u,\"native_id\":%u,\"character\":%u,\"placement\":%u,\"hp\":%lld,\"ki\":%.3f,\"others_arg\":%u,\"special_arg\":%u,\"alternate_arg\":%s,\"raw_percent\":[",
   (unsigned long long)GetTickCount64(),i,j,groups.groups[i].state,groups.count,item.native_id,character,read<uint32_t>(entry),(long long)read<int64_t>(stats+0x18),double(read<float>(stats+0x4c)),unsigned(others),unsigned(special),alternate?"true":"false");
  for(unsigned j=0;j<16;++j)std::fprintf(log_file,j?",%u":"%u",unsigned(read<uint16_t>(row+0x1a8+j*2)));
  std::fprintf(log_file,"],\"hp_difficulty_weights\":[");for(unsigned j=0;j<6;++j)std::fprintf(log_file,j?",%.3f":"%.3f",double(read<float>(base+(alternate?0x155d9c8:0x155d9e0)+4*j)));
  std::fprintf(log_file,"],\"ki_difficulty_weights\":[");for(unsigned j=0;j<6;++j)std::fprintf(log_file,j?",%.3f":"%.3f",double(read<float>(base+(alternate?0x155d9f8:0x155da10)+4*j)));
  std::fprintf(log_file,"]}\n");
 }
}
static void native_state(uintptr_t owner){
 if(!owner||!log_file)return;
 std::array<unsigned char,0x170> tokoyo{};SIZE_T got=0;
 if(!ReadProcessMemory(GetCurrentProcess(),(void*)(owner+0x2040),tokoyo.data(),tokoyo.size(),&got)||got!=tokoyo.size())return;
 std::fprintf(log_file,"{\"tick\":%llu,\"event\":\"native_session_snapshot\",\"world\":%d,\"floor\":%d,\"native_enemy_slot\":%d,\"batch_done\":%u,\"network_state\":%d,\"tokoyo_raw\":\"",
  (unsigned long long)GetTickCount64(),read<int>(owner+0x21b8),read<int>(owner+0x21b4),read<int>(owner+0x3470+0x798),unsigned(read<uint8_t>(owner+0x3470+0x7c2)),read<int>(base+0x1cef8f8));
 for(auto byte:tokoyo)std::fprintf(log_file,"%02x",byte);
 std::fprintf(log_file,"\",\"players\":[");
 for(unsigned i=0;i<4;++i){
  auto actor=read<uintptr_t>(base+0x1e661d0+24*i),stats=read<uintptr_t>(actor+0x270);bool valid=actor&&read<uintptr_t>(stats)==actor;
  std::fprintf(log_file,i?",{":"{");
  std::fprintf(log_file,"\"index\":%u,\"present\":%s,\"entity\":%d,\"dead\":%d,\"hp\":%lld}",i,valid?"true":"false",valid?read<int>(actor):0,valid?read<int>(stats+0x10):0,valid?(long long)read<int64_t>(stats+0x20):0ll);
 }
 std::fprintf(log_file,"]}\n");
}
static DWORD WINAPI worker(void*){
 wchar_t filename[32768]{};GetModuleFileNameW(module,filename,32768);
 std::filesystem::path dll(filename),dir=dll.parent_path();
 auto game=std::filesystem::path(filename);wchar_t executable[32768]{};GetModuleFileNameW(nullptr,executable,32768);game=std::filesystem::path(executable).parent_path();
 log_file=_wfopen((dir/L"coop-probe.ndjson").c_str(),L"wb");if(!log_file)return 0;
 DeleteFileW((dir/L"coop-status.json").c_str());
 base=(uintptr_t)GetModuleHandleW(nullptr);
 if(read<uint32_t>(base+0x107aec0)!=0x3d83c032||read<uint64_t>(base+0x374270)!=0x8b4820ec83485340ull){log("native_signature_rejected");std::fclose(log_file);return 0;}
 SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_BELOW_NORMAL);
 wchar_t stop_name[128]{};swprintf(stop_name,128,L"Local\\EndlessDepths.CoopProbe.Stop.%lu",GetCurrentProcessId());
 auto stop=CreateEventW(nullptr,TRUE,FALSE,stop_name);
 if(!stop){std::fclose(log_file);return 0;}
 // Pin before publishing code that the launcher may otherwise unload.
 HMODULE pinned=nullptr;GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,(LPCWSTR)&worker,&pinned);
 std::array<uint8_t,32> digest{};log("fingerprint_begin");
 std::array<uint8_t,32> graphics_digest{};
 bool graphics_available=fingerprint(game,dll,graphics_digest,log_file);
 if(!graphics_available)log("graphics_fingerprint_unavailable");
 if(!fingerprint(game,dll,digest,nullptr,false)){log("fingerprint_failed");CloseHandle(stop);std::fclose(log_file);return 0;}
 log("fingerprint_ready");
 SteamTransport transport;if(!transport.initialize()){log("steam_interface_unavailable");CloseHandle(stop);std::fclose(log_file);return 0;}
 log("steam_ready",transport.self);
 uint64_t nonce=0,lobby=0,status_at=0,native_at=0;std::unique_ptr<Rehearsal> rehearsal;
 const auto began=GetTickCount64();unsigned last_members=999;uint64_t last_lobby=0;
 while(WaitForSingleObject(stop,100)==WAIT_TIMEOUT){
  auto now=GetTickCount64();if(now-began>=1800000){log("automatic_stop_30_minutes");break;}
  auto owner=read<uintptr_t>(base+0x1e19c90);
  auto party=read_native_party(base,[](uintptr_t address,void* data,size_t size){SIZE_T got=0;return ReadProcessMemory(GetCurrentProcess(),(void*)address,data,size,&got)&&got==size;});
  auto native_lobby=party.lobby;int steam_members=transport.party_size(native_lobby);
  unsigned members=std::max(party.active_players,steam_members>0?unsigned(steam_members):0u);
  bool steam_host=transport.owner(native_lobby)==transport.self;
  auto native_peers=transport.partners(native_lobby,steam_host);
  const char* discovery_source="steam_lobby";
  if(native_peers.empty()&&party.host){steam_host=party.host==transport.self;native_peers=native_partners(party,transport.self,steam_host);discovery_source="native_connections";}
  if(native_peers.empty())discovery_source="unresolved";
  if(members!=last_members||native_lobby!=last_lobby){log("native_party_observed",members,native_lobby,party.peers.size());last_members=members;last_lobby=native_lobby;}
  auto role=read<int>(owner+0x1d40);auto tokoyo=read<uint8_t>(owner+0x2040);
  // The live Steam member list is mandatory. Never use a remembered Steam ID.
  // A lobby can exist before the native Tokoyo role is assigned. Rehearse
  // communication there, while recording the game's separate role below.
  if(native_peers.empty()){
   if(rehearsal){log("party_left");rehearsal.reset();}lobby=0;
  }else if(!rehearsal||native_lobby!=lobby||native_peers!=rehearsal->peers||steam_host!=rehearsal->host){
   rehearsal.reset();
   if(BCryptGenRandom(nullptr,(PUCHAR)&nonce,sizeof nonce,BCRYPT_USE_SYSTEM_PREFERRED_RNG)<0||!nonce)break;
   lobby=native_lobby;rehearsal=std::make_unique<Rehearsal>(transport,steam_host,nonce,digest,native_peers,now,static_cast<void(*)(const char*,uint64_t,uint64_t,uint64_t)>(&log));
   log("party_bound",lobby,native_peers.size(),steam_host);
  }
  if(rehearsal)rehearsal->tick(now);
  if((tokoyo||rehearsal)&&now-native_at>=250){native_at=now;native_state(owner);}
  if(now-status_at>=1000){
   status_at=now;actors(owner);
   auto path=dir/L"coop-status.json",temp=dir/L"coop-status.tmp";auto f=_wfopen(temp.c_str(),L"wb");
   if(f){auto node=rehearsal?&rehearsal->node():nullptr;
    std::fprintf(f,"{\"probe_only\":true,\"gameplay_enabled\":false,\"pid\":%lu,\"native_role\":%d,\"tokoyo\":%u,\"party_members\":%u,\"native_players\":%u,\"steam_lobby_members\":%d,\"steam_lobby_id\":%llu,\"discovery_source\":\"%s\",\"native_table_readable\":%s,\"native_host_id\":%llu,\"compatibility_mismatch\":%s,\"peer_bound\":%s,\"handshake_ready\":%s,\"rehearsal_groups\":%u,\"round\":%u,\"batch\":%u,\"kills\":%u,\"map_verified\":false,\"graphics_fingerprint\":\"",GetCurrentProcessId(),role,unsigned(tokoyo),members,party.active_players,steam_members,(unsigned long long)native_lobby,discovery_source,party.table_readable?"true":"false",(unsigned long long)party.host,rehearsal&&rehearsal->compatibility_mismatch?"true":"false",rehearsal?"true":"false",rehearsal&&rehearsal->ready()?"true":"false",rehearsal?rehearsal->completed:0,node?node->round:0,node?node->batch:0,node?node->kills:0);
    for(auto byte:graphics_digest)std::fprintf(f,"%02x",byte);std::fprintf(f,"\",\"graphics_fingerprint_available\":%s,\"native_peer_ids\":[",graphics_available?"true":"false");
    for(size_t i=0;i<party.peers.size();++i)std::fprintf(f,i?",%llu":"%llu",(unsigned long long)party.peers[i].steam);
    std::fprintf(f,"]}\n");std::fclose(f);MoveFileExW(temp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING);}
   std::fflush(log_file);
  }
 }
 rehearsal.reset();log("stopped");CloseHandle(stop);std::fclose(log_file);log_file=nullptr;
 if(auto f=_wfopen((dir/L"coop-status.tmp").c_str(),L"wb")){
  std::fprintf(f,"{\"probe_only\":true,\"gameplay_enabled\":false,\"stopped\":true,\"pid\":%lu}\n",GetCurrentProcessId());std::fclose(f);
  MoveFileExW((dir/L"coop-status.tmp").c_str(),(dir/L"coop-status.json").c_str(),MOVEFILE_REPLACE_EXISTING);
 }
 return 0;
}
static DWORD WINAPI guarded_worker(void*){
 wchar_t name[128]{};swprintf(name,128,L"Local\\EndlessDepths.CoopProbe.Worker.%lu",GetCurrentProcessId());
 auto lock=CreateMutexW(nullptr,FALSE,name);
 auto result=lock?WaitForSingleObject(lock,0):WAIT_FAILED;
 if(result==WAIT_OBJECT_0||result==WAIT_ABANDONED){worker(nullptr);ReleaseMutex(lock);}
 if(lock)CloseHandle(lock);worker_running=false;return 0;
}
extern "C" __declspec(dllexport) DWORD WINAPI StartCoopProbe(void*){
 bool expected=false;if(!worker_running.compare_exchange_strong(expected,true))return 2;
 auto thread=CreateThread(nullptr,0,guarded_worker,nullptr,0,nullptr);
 if(!thread){worker_running=false;return 0;}CloseHandle(thread);return 1;
}
extern "C" __declspec(dllexport) DWORD WINAPI QueryCoopProbe(void*){return worker_running?1:0;}
BOOL WINAPI DllMain(HINSTANCE h,DWORD reason,LPVOID){if(reason==DLL_PROCESS_ATTACH){module=h;DisableThreadLibraryCalls(h);StartCoopProbe(nullptr);}return TRUE;}
