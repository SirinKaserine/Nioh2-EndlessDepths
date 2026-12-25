// Two UI-only ranges share the native 26-30 backend, preserving its save limits.
using EntryInit=void(__fastcall*)(uintptr_t);static EntryInit original_entry_init;
using EntryFormat=int(__fastcall*)(uintptr_t,wchar_t*,size_t,int);static EntryFormat original_entry_format;
using EntryStart=uintptr_t(__fastcall*)(uintptr_t,int,int,bool);static EntryStart original_entry_start;
using WorldRequest=uintptr_t(__fastcall*)(uintptr_t,int);static WorldRequest original_world_request;
using WorldReady=bool(__fastcall*)(uintptr_t,int);static WorldReady original_world_ready;
static bool __fastcall world_ready(uintptr_t state,int world){
 ++calls;
 session_resume();
 if(!stop_requested&&valid(owner()+0x3470)&&state==owner()+0x21b0&&(world==2||world==4)&&get<int>(state+0x294)==3)world=3;
 auto result=original_world_ready(state,world);--calls;return result;
}
static bool entrance_available(){
 if(!framework_enabled)return false;
 auto o=owner(),inv=get<uintptr_t>(base+0x1e66418);
 return o&&inv&&get<int>(o+0x1d40)==0&&get<uint8_t>(inv+0x7b8a3)&&get<uint8_t>(inv+0x7b8a5)&&
  reinterpret_cast<unsigned(__fastcall*)(uintptr_t)>(base+0xa1fd80)(inv)>=138;
}
static int __fastcall entry_format(uintptr_t menu,wchar_t* text,size_t capacity,int value){
 ++calls;int result=original_entry_format(menu,text,capacity,value>=115&&value<=116?114:value);
 if(!stop_requested&&value>=115&&value<=116&&entrance_available()&&capacity>8){
  size_t n=0;while(n<capacity&&text[n])++n;
  if(n<capacity){size_t begin=n;while(begin&&text[begin-1]>=L'0'&&text[begin-1]<=L'9')--begin;
   if(begin<n&&begin+6<capacity){wcscpy(text+begin,value==115?L"31-35":L"\x221e");result=(int)wcslen(text);}}
 }
 --calls;return result;
}
static void __fastcall entry_init(uintptr_t menu){
 ++calls;original_entry_init(menu);
 if(!stop_requested&&entrance_available()&&get<int>(menu+0x90)==1){
  auto counter=get<uintptr_t>(menu+0xb8),vt=get<uintptr_t>(counter);
  if(vt>=base&&vt<base+0x34e0000){
   auto count=reinterpret_cast<int(__fastcall*)(uintptr_t)>(get<uintptr_t>(vt+0x40))(counter);
   if(count==114){
    using Initialize=bool(__fastcall*)(uintptr_t,int,int,bool,int,int);
    if(reinterpret_cast<Initialize>(get<uintptr_t>(vt+0x10))(counter,116,1,true,0,0)){
     reinterpret_cast<void(__fastcall*)(uintptr_t,int)>(get<uintptr_t>(vt+0x160))(counter,0);
     wchar_t label[64]{};entry_format(menu,label,64,116);
     reinterpret_cast<void(__fastcall*)(uintptr_t,int,const wchar_t*,int)>(base+0x10f2390)(get<uintptr_t>(menu+0xa8),0x13,label,(int)wcslen(label)+1);
     event("extended_floor_options_added",115,116,134);
    }else event("floor_counter_extension_failed");
   }else event("floor_counter_unexpected",count);
  }
 }
 --calls;
}
static uintptr_t __fastcall entry_start(uintptr_t menu,int cups,int floor,bool coop){
 ++calls;menu_suspended_visit=false;auto mode=endless::selected_mode(floor);bool selected=!stop_requested&&!coop&&mode!=endless::SessionMode::Native&&entrance_available();
 // Never send an out-of-range synthetic floor to native world loading.
 if(mode!=endless::SessionMode::Native){if(!selected){event("extended_entry_rejected");--calls;return 0;}floor=134;}
 release_lightning();restore(owner()+0x3470);session_mode=mode;entry_active=selected;
 if(selected&&!load_pool_settings()){entry_active=false;event("entry_pool_load_failed");--calls;return 0;}
 session_mark(selected);record_enter(infinite_mode());needs_refresh=true;sets=0;phase=0;armed=false;selected_floor=0;revenge_pending=0;encounter_boss=0;player_was_dead=false;reset_observation();
 event(selected?(expedition_mode()?"expedition_entry_selected":"infinite_entry_selected"):"native_entry_selected",floor,cups,coop);
 auto result=original_entry_start(menu,cups,floor,coop);--calls;return result;
}
static uintptr_t __fastcall world_request(uintptr_t state,int world){
 ++calls;auto o=owner();
 session_resume();
 if(!stop_requested&&valid(o+0x3470)&&state==o+0x21b0&&get<int>(state+8)==1&&world==2){
  world=3;event("boat_direct_to_crucible",134,get<int>(state+0x24c));
 }
 auto result=original_world_request(state,world);--calls;return result;
}
using PrepareWorld=void(__fastcall*)(uintptr_t,int);static PrepareWorld original_prepare_world;
static void __fastcall prepare_world(uintptr_t state,int world){
 ++calls;
 if(!stop_requested&&valid(owner()+0x3470)&&state==owner()+0x21b0&&(world==2||world==4)){
  world=3;event("direct_crucible_prepared",get<int>(state+4));
 }
 original_prepare_world(state,world);--calls;
}
