#pragma once
// Only atomic summaries cross from the owning game thread to the status writer.
// Disk output runs on the worker, never in the frame update.
#include "account_records.hpp"
static std::atomic<int> coop_public_stage{0},coop_public_members{0},coop_public_host{0},coop_public_ready{0};
static std::atomic<int> coop_public_world{0},coop_public_floor{0},coop_public_phase{0},coop_public_halted{0};
static std::atomic<unsigned> coop_public_round{0},coop_public_batch{0},coop_public_kills{0};
static std::atomic<unsigned> coop_public_boss0{0},coop_public_boss1{0},coop_public_boss2{0};
static std::atomic<int> coop_public_stop_allowed{1};
static std::atomic<int> coop_public_network{-1},coop_public_role{0},coop_public_expedition{0},coop_public_network_context{0};
static std::atomic<int> coop_public_armed{0};
static std::atomic<int> coop_public_bound{0};
static std::atomic<unsigned> coop_public_hello_sent{0},coop_public_hello_received{0},coop_public_hello_mismatches{0};
static void coop_write_status(){
 coop_persist_account();
 static char last[4096]{};
 char json[4096];
 int used=snprintf(json,sizeof json,"{\"dll\":\"EndlessRuntime.dll\",\"account\":\"%llu\",\"account_best\":%u,\"completed_runs\":%u,\"pid\":%lu,\"test_version\":\"0.8.0\",\"release_version\":\"1.2.0-preview.1\",\"gameplay_enabled\":true,\"diagnostics\":%d,\"stage\":%d,\"members\":%d,\"host\":%d,\"ready\":%d,\"world\":%d,\"floor\":%d,\"phase\":%d,\"halted\":%d,\"round\":%u,\"batch\":%u,\"kills\":%u,\"bosses\":[%u,%u,%u],\"safe_to_stop\":%d",
 (unsigned long long)coop_account_id,coop_account_best.load(),coop_account_runs.load(),GetCurrentProcessId(),int(coop_diagnostics.load()),coop_public_stage.load(),coop_public_members.load(),coop_public_host.load(),coop_public_ready.load(),coop_public_world.load(),coop_public_floor.load(),coop_public_phase.load(),coop_public_halted.load(),coop_public_round.load(),coop_public_batch.load(),coop_public_kills.load(),coop_public_boss0.load(),coop_public_boss1.load(),coop_public_boss2.load(),coop_public_stop_allowed.load());
 used+=snprintf(json+used,sizeof(json)-used,",\"native_network_state\":%d,\"native_role\":%d,\"native_expedition\":%d,\"network_context\":%d,\"armed\":%d",coop_public_network.load(),coop_public_role.load(),coop_public_expedition.load(),coop_public_network_context.load(),coop_public_armed.load());
 // The optional diagnostic captures the same published table that players see.
 if(coop_diagnostics)used+=snprintf(json+used,sizeof(json)-used,",\"peer_bound\":%d,\"hello_sent\":%u,\"hello_received\":%u,\"hello_mismatches\":%u",coop_public_bound.load(),coop_public_hello_sent.load(),coop_public_hello_received.load(),coop_public_hello_mismatches.load());
 // Never block the game thread to take a status snapshot.
 CoopDisplayState snapshot{};bool snapshot_ok=false;
 if(coop_diagnostics&&coop_account_id.load()&&coop_display)for(int attempt=0;attempt<2;++attempt){
  auto sequence=coop_display->sequence;if(sequence&1)continue;
  MemoryBarrier();memcpy(&snapshot,coop_display,sizeof snapshot);MemoryBarrier();
  if(sequence==coop_display->sequence){snapshot_ok=true;break;}
 }
 if(snapshot_ok){
  used+=snprintf(json+used,sizeof(json)-used,",\"accounts\":[");
  for(int i=0;i<3;++i)used+=snprintf(json+used,sizeof(json)-used,"%s{\"steam\":\"%llu\",\"best\":%u,\"runs\":%u,\"rtt\":%u}",i?",":"",(unsigned long long)snapshot.steam[i],snapshot.best[i],snapshot.runs[i],snapshot.rtt[i]);
  used+=snprintf(json+used,sizeof(json)-used,"]");
 }
 snprintf(json+used,sizeof(json)-used,"}\n");
 if(!strcmp(last,json))return;
 wchar_t path[32768],temporary[32768];
 swprintf(path,32768,L"%ls\\battle-status.json",directory);swprintf(temporary,32768,L"%ls.tmp",path);
 auto f=_wfopen(temporary,L"wb");if(!f)return;
 bool ok=fputs(json,f)>=0;if(fclose(f))ok=false;
 if(ok&&MoveFileExW(temporary,path,MOVEFILE_REPLACE_EXISTING))strcpy(last,json);
}
