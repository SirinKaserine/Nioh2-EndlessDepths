// Account persistence is performed by the existing low-frequency worker.
// The game thread publishes numbers only: no disk flush on a kill or a frame.
#include "battle_rules.hpp"
#include "battle_display_state.hpp"
static std::atomic<uint64_t> coop_account_id{0};
static std::atomic<uint32_t> coop_account_best{0},coop_account_runs{0};
static wchar_t coop_account_path[32768]{};
static uint32_t coop_written_best=0,coop_written_runs=0;
static endless::coop::AccountRecord coop_accounts[3]{};
static uint32_t coop_account_rtt[3]{};
static uint32_t coop_room_best=0;
static HANDLE coop_display_mapping=nullptr;
static CoopDisplayState* coop_display=nullptr;
static void coop_account_init(uint64_t steam){
 if(!steam)return;
 wchar_t game[32768]{};GetModuleFileNameW(nullptr,game,32768);auto slash=wcsrchr(game,L'\\');if(!slash)return;*slash=0;
 wchar_t folder[32768]{};swprintf(folder,32768,L"%ls\\EndlessDepths",game);CreateDirectoryW(folder,nullptr);
 swprintf(folder,32768,L"%ls\\EndlessDepths\\CoopRecords",game);CreateDirectoryW(folder,nullptr);
 swprintf(coop_account_path,32768,L"%ls\\%llu.ini",folder,(unsigned long long)steam);
 auto best=GetPrivateProfileIntW(L"CoopAccount",L"BestKills",0,coop_account_path);
 auto runs=GetPrivateProfileIntW(L"CoopAccount",L"CompletedRuns",0,coop_account_path);
 coop_account_best=best<=endless::coop::record_limit?best:0;
 coop_account_runs=runs<=endless::coop::record_limit?runs:0;
 coop_written_best=coop_account_best;coop_written_runs=coop_account_runs;
 wchar_t name[128];swprintf(name,128,L"Local\\EndlessDepths.CoopDisplay.%lu",GetCurrentProcessId());
 coop_display_mapping=CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,sizeof(CoopDisplayState),name);
 if(coop_display_mapping)coop_display=static_cast<CoopDisplayState*>(MapViewOfFile(coop_display_mapping,FILE_MAP_WRITE,0,0,sizeof(CoopDisplayState)));
 if(coop_display){memset(coop_display,0,sizeof(*coop_display));coop_display->version=3;coop_display->local_account=steam;}
 coop_account_id=steam; // Publish after all startup-only fields are initialized.
}
static void coop_persist_account(){
 if(!coop_account_id.load())return;
 auto best=coop_account_best.load(),runs=coop_account_runs.load();
 if(!coop_account_path[0]||(best==coop_written_best&&runs==coop_written_runs))return;
 wchar_t temp[32768];swprintf(temp,32768,L"%ls.tmp",coop_account_path);
 auto f=_wfopen(temp,L"wb");if(!f)return;
 bool ok=fprintf(f,"[CoopAccount]\nVersion=1\nSteamID=%llu\nBestKills=%u\nCompletedRuns=%u\n",(unsigned long long)coop_account_id,best,runs)>0;
 if(fclose(f))ok=false;
 if(ok&&MoveFileExW(temp,coop_account_path,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)){coop_written_best=best;coop_written_runs=runs;}
}
static void coop_receive_account(const endless::coop::AccountRecord& record){
 for(auto& r:coop_accounts)if(r.steam==record.steam||!r.steam){r=record;break;}
 if(record.steam==coop_account_id){coop_account_best=std::max(coop_account_best.load(),record.best);coop_account_runs=std::max(coop_account_runs.load(),record.runs);}
}
static void coop_close_display(){
 coop_persist_account();
 if(coop_display){coop_display->visible=0;UnmapViewOfFile(coop_display);coop_display=nullptr;}
 if(coop_display_mapping){CloseHandle(coop_display_mapping);coop_display_mapping=nullptr;}
}
