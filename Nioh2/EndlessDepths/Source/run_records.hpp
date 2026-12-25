#include "run_record_rules.hpp"
#include "hud_counter_rules.hpp"
#include <mutex>
static std::recursive_mutex record_mutex;
static endless::RunRecord run_record;
static endless::VisitCounter record_visit;
static int record_slot=-1;static bool record_session=false;
static wchar_t record_path[32768]{};
static int active_save_slot(){
 // Native autosave: 141a530 -> 141a6c0 -> 14260e0 reads context+20.
 // This is the loaded character's slot, not the load-menu cursor.
 auto manager=get<uintptr_t>(base+0x1f21868),context=get<uintptr_t>(manager);
 if(!manager||!context)return -1;
 int slot=get<int>(context+0x20);return slot>=0&&slot<100?slot:-1;
}
static void write_run_record(){
 if(record_slot<0||!record_path[0])return;
 wchar_t temporary[32768];swprintf(temporary,32768,L"%ls.tmp",record_path);
 auto f=_wfopen(temporary,L"wb");if(!f){event("record_write_failed",GetLastError());return;}
 bool ok=fprintf(f,"[Records]\nVersion=1\nBest=%u\nPrevious=%u\n",run_record.best,run_record.previous)>0;
 if(fclose(f)!=0)ok=false;
 if(!ok||!MoveFileExW(temporary,record_path,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))event("record_write_failed",GetLastError());
}
static void record_finish(const char* reason){
 std::lock_guard<std::recursive_mutex> lock(record_mutex);
 if(run_record.finish()){write_run_record();event(reason,record_slot,run_record.previous,run_record.best);}
}
static void record_enter(bool selected){
 std::lock_guard<std::recursive_mutex> lock(record_mutex);
 if(record_session)record_finish("run_left");
 record_session=selected;run_record={};record_slot=-1;record_path[0]=0;
 record_visit.set_inside(false);record_visit.set_inside(selected);
 if(!selected)return;
 record_slot=active_save_slot();if(record_slot<0){event("record_slot_unknown");return;}
 wchar_t folder[32768];swprintf(folder,32768,L"%ls\\Records",directory);CreateDirectoryW(folder,nullptr);
 swprintf(record_path,32768,L"%ls\\SAVEDATA%02d.ini",folder,record_slot);
 auto best=GetPrivateProfileIntW(L"Records",L"Best",0,record_path),previous=GetPrivateProfileIntW(L"Records",L"Previous",0,record_path);
 if(best<=endless::RunRecord::limit)run_record.best=best;
 if(previous<=endless::RunRecord::limit)run_record.previous=previous;
 if(run_record.previous>run_record.best)run_record.best=run_record.previous;
 event("run_profile_loaded",record_slot,run_record.best,run_record.previous);
}
static void record_kill(){
 std::lock_guard<std::recursive_mutex> lock(record_mutex);
 if(!record_session)return;
 record_visit.add(); // Includes a confirmed defeat simultaneous with player death.
 // Current count is live shared memory. Previous is persisted on death/exit;
 // avoid a synchronous disk flush on every defeat just to save the hidden best.
 if(run_record.kill())event("run_kill",record_slot,run_record.current,run_record.best);
}
static void record_tick(uintptr_t m){
 std::lock_guard<std::recursive_mutex> lock(record_mutex);
 bool in_floor=infinite_mode()&&valid(m)&&!stop_requested;
 if(record_session&&!in_floor){record_finish("run_left");record_session=false;record_visit.set_inside(false);}
 if(in_floor&&!record_session)record_enter(true);
 if(in_floor&&record_session){
  // A character switch must never continue writing to the previous slot.
  if(active_save_slot()!=record_slot)record_enter(true);
  auto actor=get<uintptr_t>(base+0x1e661d0),stats=get<uintptr_t>(actor+0x270);
  if(actor&&get<uintptr_t>(stats)==actor){
   if(get<int>(stats+0x10)==1){if(run_record.death()){write_run_record();event("run_died",record_slot,run_record.previous,run_record.best);}}
   else if(get<int64_t>(stats+0x20)>0){
    if(get<int>(m+0x798)<0)run_record.revive();
    if(get<int>(owner()+0x21b8)==3&&get<uint8_t>(owner()+0x33e3)&&get<int>(m+0x798)>=0)run_record.start();
   }
  }
 }
 if(label_state){
  InterlockedIncrement(&label_state->record_sequence);
  auto world=get<int>(owner()+0x21b8);
  label_state->records_visible=in_floor&&record_session&&(world==1||world==3);
  label_state->current=run_record.current;label_state->best=run_record.best;label_state->previous=run_record.previous;label_state->profile_known=record_slot>=0;
  label_state->ordinal=endless::solo_boss_ordinal(run_record.current,in_floor&&!run_record.dead,
   world==3&&get<uint8_t>(owner()+0x33e3)&&encounter_actor&&encounter_boss);
  label_state->session_total=record_visit.total;
  InterlockedIncrement(&label_state->record_sequence);
 }
}
