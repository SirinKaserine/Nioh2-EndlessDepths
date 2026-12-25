// Re-run only the boss-dependent part of the installed arena script.
// A private native VM shares the loaded script context. Its temporary hooks
// suppress the two fixed scenery placements and door setup in that function.
// The game's defeat fade is retained; next-spawn cleanup also covers a change
// of gadget family, which the native first-boss-only setup does not handle.
#include "arena_safety.hpp"
static thread_local uint32_t prop_script_type=0;
static uintptr_t prepared_prop_entry=0;
using ExistsType=bool(__fastcall*)(uintptr_t,uint32_t);static ExistsType original_exists_type;
using ModelGadget=uintptr_t(__fastcall*)(uintptr_t,const char*,int,int,uintptr_t,uintptr_t,uintptr_t,int);static ModelGadget original_model_gadget;
using ScriptWrapper=uint16_t(__fastcall*)(uintptr_t);static ScriptWrapper original_door;
using SpawnGroup=void(__fastcall*)(uintptr_t,uintptr_t);static SpawnGroup original_spawn;
static bool special_type(uint32_t id){return id==938259||id==211693||id==257396;}
static void avoid_prop_overlap(uintptr_t pos,float radius){
 auto player=get<uintptr_t>(base+0x1e661d0),stats=get<uintptr_t>(player+0x270);
 if(get<int>(player)!=100||get<uintptr_t>(stats)!=player||get<int>(stats+0x10)==1)return;
 endless::ArenaPoint current{get<float>(player+0xf0),get<float>(player+0xf4),get<float>(player+0xf8)};
 endless::ArenaPoint prop{get<float>(pos),get<float>(pos+4),get<float>(pos+8)},target{};
 if(!endless::avoid_arena_prop(current,prop,radius,target))return;
 alignas(16) float vector[4]={target.x,target.y,target.z,1};
 // Same transform and physics-reset flags as native Character::SetPosition.
 reinterpret_cast<void(__fastcall*)(uintptr_t,void*)>(base+0x801930)(player,vector);
 put<uint8_t>(player+0x528,1);put<uint16_t>(player+0x52a,0x100);
 event("arena_player_moved_clear",prop_script_type,(int64_t)target.x,(int64_t)target.z);
}
static bool __fastcall exists_type(uintptr_t m,uint32_t id){
 ++calls;bool result;
 if(prop_script_type&&(uintptr_t)__builtin_return_address(0)==base+0x9eb427)result=id==prop_script_type;
 else if(valid(m)&&!stop_requested){
  // Native code compares the unremapped placement character, so extra bosses
  // otherwise skip battle registration, the spawn callback, camera and music.
  result=false;
  for(auto native_id:last_written){auto native=endless::boss(native_id);auto logical=endless::boss(endless::logical_id(boss_aliases,native_id));
   if(native&&logical&&logical->character==id&&original_exists_type(m,native->character)){result=true;break;}
  }
 }
 else result=original_exists_type(m,id);
 --calls;return result;
}
static uintptr_t __fastcall model_gadget(uintptr_t stage,const char* name,int id,int group,uintptr_t pos,uintptr_t rotation,uintptr_t scale,int flags){
 ++calls;uintptr_t result=0;
 if(!prop_script_type||strcmp(name,"s050-tree-boss-03")==0||strcmp(name,"S800-tourou-yoshitsune")==0){
  if(prop_script_type==257396)avoid_prop_overlap(pos,180);
  if(prop_script_type==938259)avoid_prop_overlap(pos,360);
  result=original_model_gadget(stage,name,id,group,pos,rotation,scale,flags);
  if(prop_script_type){event("arena_model_created",prop_script_type,id,result);
   event("arena_model_xyz",(int64_t)get<float>(pos),(int64_t)get<float>(pos+4),(int64_t)get<float>(pos+8));
   event("arena_model_scale",(int64_t)(get<float>(scale)*1000),(int64_t)(get<float>(scale+4)*1000),(int64_t)(get<float>(scale+8)*1000));}
 }
 --calls;return result;
}
static uint16_t __fastcall door(uintptr_t vm){
 ++calls;uint16_t result;
 if(prop_script_type)result=reinterpret_cast<uint16_t(__fastcall*)(uintptr_t)>(base+0x232060)(vm);
 else result=original_door(vm);
 --calls;return result;
}
static int set_webs_visible(bool shown){
 auto stage_owner=get<uintptr_t>(base+0x1e19c80);if(!stage_owner)return 0;
 auto banks=reinterpret_cast<uintptr_t(__fastcall*)(uintptr_t,int)>(base+0x1134a70)(stage_owner,get<int>(stage_owner+0x10));if(!banks)return 0;
 int found=0;
 for(int i=0;i<11;++i){auto slot=banks+8+i*0x18;if(get<int>(slot)!=1)continue;auto stage=get<uintptr_t>(slot+0x10),list=get<uintptr_t>(stage+0x30);
  auto b=get<uintptr_t>(list+8),e=get<uintptr_t>(list+0x10);if(!b||e<b||e-b>100000*8)continue;
  for(auto p=b;p<e;p+=8){auto model=get<uintptr_t>(p),desc=get<uintptr_t>(model+0x38);if(!desc)continue;auto name=desc+get<uint32_t>(desc+4);
   char text[64]{};SIZE_T n=0;ReadProcessMemory(GetCurrentProcess(),(void*)name,text,63,&n);
   if(strcmp(text,"s090-cave-cobweb-01")==0||strcmp(text,"s090-cave-cobweb-02")==0){
    put<uint8_t>(model+0x18,shown?1:0);
    // Native FadeOutByName changes this bank's shared fade, not only visibility.
    // Restore both endpoints, current opacity and the finished fade timer.
    if(shown){put<float>(list+0x184,1);put<float>(list+0x188,1);put<float>(list+0x18c,1);
    put<float>(list+0x190,0);put<float>(list+0x194,0);}++found;
   }
  }
 }
 event(shown?"arena_webs_shown":"arena_webs_hidden",found);return found;
}
static void prop_snapshot(uint32_t type){
 int gadget=type==938259?2203:type==257396?8200:9100;
 int first=gadget==9100?0:1,last=gadget==8200?8:gadget==9100?4:4;
 for(int i=first;i<=last;++i){auto g=reinterpret_cast<uintptr_t(__fastcall*)(int,uint16_t)>(base+0x11449b0)(gadget,i);auto state=get<uintptr_t>(g+0x80);event("arena_gadget_state",gadget,i,state?get<int>(state+0x18):-1);}
}
static bool retire_old_props(uint32_t type){
 int kind=type==938259?2203:type==257396?8200:9100;
 int first=kind==9100?0:1,last=kind==8200?8:4,removed=0;
 for(int i=first;i<=last;++i){
  auto lookup=reinterpret_cast<uintptr_t(__fastcall*)(int,uint16_t)>(base+0x11449b0);
  auto old=lookup(kind,i);if(!old)continue;
  // Native Gadget::Create requires no existing actor with this type/instance.
  // Defeat hides the gadget but leaves its actor in the hash table. Calling
  // Create again otherwise returns null and crashes at native 0x114810f.
  reinterpret_cast<void(__fastcall*)(uintptr_t)>(base+0x1147830)(old);
  if(lookup(kind,i)){event("arena_retirement_failed",kind,i);return false;}
  ++removed;
 }
 event("arena_old_gadgets_retired",kind,removed);return true;
}
static bool prepare_props(uint32_t type){
 // Native defeat callbacks can retain the preceding boss's gadget family.
 // Clear every family before the next boss, including bosses without props.
 for(auto old_type:{938259u,257396u,211693u})if(!retire_old_props(old_type))return false;
 if(type!=211693)set_webs_visible(false);
 if(!special_type(type))return true;
 auto manager=get<uintptr_t>(owner()+8),context=get<uintptr_t>(manager+0x18);
 if(!context||!get<uintptr_t>(context+0x468)){event("arena_script_context_missing",type);return false;}
 alignas(16) unsigned char desc[0x50]{};
 memcpy(desc+8,&context,8);*reinterpret_cast<uint16_t*>(desc+0x10)=0x100;desc[0x48]=1;
 auto vm=reinterpret_cast<uintptr_t(__fastcall*)(void*,uintptr_t)>(base+0x10f60f0)(desc,0);
 if(!vm){event("arena_vm_creation_failed",type);return false;}
 reinterpret_cast<void(__fastcall*)(uintptr_t,uintptr_t)>(base+0x10f65f0)(vm,base+0x15ee5c0);
 bool found=reinterpret_cast<bool(__fastcall*)(uintptr_t,const char*,int)>(base+0x10f66c0)(vm,"setup_gadget_placement_boss",0);
 if(found){
  event("arena_setup_begin",type);prop_snapshot(type);
  if(type==211693)set_webs_visible(true);
  prop_script_type=type;
  auto result=reinterpret_cast<bool(__fastcall*)(uintptr_t)>(base+0x10f6730)(vm);
  prop_script_type=0;
  event("arena_setup_returned",type,result,get<uint8_t>(vm+1));prop_snapshot(type);
 }else event("arena_setup_function_missing",type);
 reinterpret_cast<void(__fastcall*)(uintptr_t)>(base+0x10f6340)(vm);
 return found;
}
static void __fastcall spawn_group(uintptr_t m,uintptr_t group){
 ++calls;
 if(valid(m)&&!stop_requested){auto b=get<uintptr_t>(group+8),e=get<uintptr_t>(group+16);
  if(e-b==0x28){eye_realm_before_spawn();auto data=get<uintptr_t>(base+0x1e19c68),tables=get<uintptr_t>(data+0x38);
   auto row=reinterpret_cast<uintptr_t(__fastcall*)(uintptr_t,int)>(base+0x68fd30)(tables,get<int>(b));
   if(row&&b!=prepared_prop_entry&&prepare_props(endless::mapped_character(boss_aliases,get<uint32_t>(row))))prepared_prop_entry=b;
  }
 }
 original_spawn(m,group);eye_sync_health();--calls;
}
