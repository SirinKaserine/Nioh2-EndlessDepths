#include "boss_label_state.hpp"
#include "boss_search_runtime.hpp"
static HANDLE label_mapping=nullptr,label_ready=nullptr;
static BossLabelState* label_state=nullptr;
static uintptr_t hidden_name_layout=0;
static void restore_boss_name(){
 if(label_state)InterlockedExchange(&label_state->visible,0);
 auto gauge=get<uintptr_t>(get<uintptr_t>(base+0x1e66400)+0x188);
 if(hidden_name_layout&&get<uintptr_t>(gauge+0x170)==hidden_name_layout)
  reinterpret_cast<bool(__fastcall*)(uintptr_t,int,bool)>(base+0x10f2d20)(hidden_name_layout,19,true);
 hidden_name_layout=0;
}
static void boss_name_tick(){
 if(!label_state)return;
 // Only this added boss needs the replacement name. The bounded alias table
 // is already owned by the runtime: no native UI/actor reads for other batches.
 bool candidate=false;
 if(entry_active&&!stop_requested)for(auto id:last_written)
  candidate|=endless::logical_id(boss_aliases,id)==1000014;
 if(!candidate){if(hidden_name_layout)restore_boss_name();return;}
 if(!label_ready){wchar_t name[120];swprintf(name,120,L"Local\\EndlessDepths.BossLabels.Ready.%lu",GetCurrentProcessId());label_ready=OpenEventW(SYNCHRONIZE,FALSE,name);}
 bool ready=label_ready&&WaitForSingleObject(label_ready,0)==WAIT_OBJECT_0;
 auto gauge=get<uintptr_t>(get<uintptr_t>(base+0x1e66400)+0x188);
 auto actor=get<uintptr_t>(gauge+0x90),layout=get<uintptr_t>(gauge+0x170),stats=get<uintptr_t>(actor+0x270);
 bool needed=ready&&!stop_requested&&valid(owner()+0x3470)&&get<int>(owner()+0x21b8)==3&&
  actor&&get<uintptr_t>(stats)==actor&&get<int>(stats+0x10)!=1&&get<int64_t>(stats+0x20)>0&&
  get<uint32_t>(get<uintptr_t>(actor+0x1688))==73402&&layout&&get<int>(gauge+0x78)==2;
 if(!needed){if(hidden_name_layout)restore_boss_name();return;}
 if(hidden_name_layout!=layout){restore_boss_name();
  if(!reinterpret_cast<bool(__fastcall*)(uintptr_t,int,bool)>(base+0x10f2d20)(layout,19,false))return;
  hidden_name_layout=layout;event("missing_boss_name_replaced",73402);
 }
 wcscpy(label_state->text,L"明智光秀");InterlockedExchange(&label_state->visible,1);
}
static void init_boss_names(){
 init_boss_search();
 wchar_t name[120];swprintf(name,120,L"Local\\EndlessDepths.BossLabels.State.%lu",GetCurrentProcessId());
 label_mapping=CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,sizeof(BossLabelState),name);
 if(label_mapping)label_state=static_cast<BossLabelState*>(MapViewOfFile(label_mapping,FILE_MAP_WRITE,0,0,sizeof(BossLabelState)));
 if(label_state){memset(label_state,0,sizeof(*label_state));label_state->version=3;}
}
static void close_boss_names(){
 close_boss_search();
 if(label_state){InterlockedExchange(&label_state->visible,0);InterlockedExchange(&label_state->records_visible,0);UnmapViewOfFile(label_state);label_state=nullptr;}
 if(label_mapping)CloseHandle(label_mapping);if(label_ready)CloseHandle(label_ready);
}
