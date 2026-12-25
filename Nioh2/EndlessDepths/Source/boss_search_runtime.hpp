#include "boss_search_state.hpp"
static HANDLE search_mapping=nullptr;
static BossSearchState* search_state=nullptr;
static long search_request=0;
static void init_boss_search(){
 wchar_t name[120];swprintf(name,120,L"Local\\EndlessDepths.BossSearch.State.%lu",GetCurrentProcessId());
 search_mapping=CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,sizeof(BossSearchState),name);
 if(search_mapping)search_state=static_cast<BossSearchState*>(MapViewOfFile(search_mapping,FILE_MAP_WRITE,0,0,sizeof(BossSearchState)));
 if(search_state){if(search_state->version!=1){memset(search_state,0,sizeof(*search_state));search_state->version=1;}InterlockedExchange(&search_state->request_id,0);}
}
static void cancel_boss_search(){if(search_state)InterlockedExchange(&search_state->request_id,0);search_request=0;}
static bool request_boss_search(const wchar_t* initial){
 if(!search_state||!search_state->renderer_pid)return false;
 auto process=OpenProcess(SYNCHRONIZE,FALSE,search_state->renderer_pid);
 bool running=process&&WaitForSingleObject(process,0)==WAIT_TIMEOUT;if(process)CloseHandle(process);if(!running)return false;
 AllowSetForegroundWindow(search_state->renderer_pid);
 wcsncpy(search_state->initial,initial,63);search_state->initial[63]=0;
 search_request=InterlockedIncrement(&search_state->serial);if(!search_request)search_request=InterlockedIncrement(&search_state->serial);
 InterlockedExchange(&search_state->request_id,search_request);return true;
}
static void close_boss_search(){
 cancel_boss_search();if(search_state){UnmapViewOfFile(search_state);search_state=nullptr;}
 if(search_mapping){CloseHandle(search_mapping);search_mapping=nullptr;}
}
