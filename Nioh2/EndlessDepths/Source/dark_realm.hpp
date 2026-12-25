// Native Tokoyami (Dark Realm), scoped to the custom arenas.
using RealmSceneMode=int(__fastcall*)(uintptr_t,int);
static RealmSceneMode original_realm_scene_mode;
static int __fastcall realm_scene_mode(uintptr_t manager,int area){
 ++calls;int result=original_realm_scene_mode(manager,area);
 // Native 996503 selects scene mode 28 specifically for Tatarimokke's
 // character 880916. The regular Dark Realm mode is 26 (997287). The only
 // consumers of this getter are the scene modulation update at 9ba0xx.
 // Keep realm activation, AI, Ki, red orbs and combat effects native.
 if(result==28&&!stop_requested&&valid(owner()+0x3470)&&manager==owner()+0x3d30&&get<int>(owner()+0x21b8)==3){
  static uint64_t logged=0;auto now=GetTickCount64();
  if(now-logged>10000){event("owl_realm_visual_normalized",area,28,26);logged=now;}
  result=26;
 }
 --calls;return result;
}
// Clearing the native switch also updates the scene's saved event flags.
static constexpr bool retires_realm_on_death(uint32_t id){return id==1000017||id==85||id==1369||id==4697;}
static bool eye_realm_retiring=false;
static int eye_realm_area=-1;
static void eye_clear_realm(){
 auto manager=owner()+0x3d30;
 auto active=reinterpret_cast<bool(__fastcall*)(uintptr_t,int)>(base+0x973190);
 auto set=reinterpret_cast<void(__fastcall*)(uintptr_t,int,bool,uint8_t)>(base+0x998580);
 for(int id:{0x7fffffff,eye_realm_area})if(id>=0&&active(manager,id)){
  set(manager,id,false,4);event("eye_dark_realm_cleared",id);
 }
}
static void eye_retire_realm(uintptr_t actor){
 if(!valid(owner()+0x3470)||get<int>(owner()+0x21b8)!=3)return;
 eye_realm_area=reinterpret_cast<int(__fastcall*)(uintptr_t,uintptr_t)>(base+0x976ad0)(owner()+0x3d30,actor);
 eye_realm_retiring=true;eye_clear_realm();
}
static void eye_realm_tick(){
 if(!eye_realm_retiring)return;
 if(!valid(owner()+0x3470)||get<int>(owner()+0x21b8)!=3){eye_realm_retiring=false;eye_realm_area=-1;return;}
 // A dying transformation can finish its realm-opening callback afterwards.
 // Only guard the gap until the next boss is spawned.
 eye_clear_realm();
}
static void eye_realm_before_spawn(){
 if(!eye_realm_retiring)return;
 eye_realm_tick();eye_realm_retiring=false;eye_realm_area=-1;
}

struct DojoRecoveryActor {uintptr_t actor=0,row=0;int entity=0;};
static DojoRecoveryActor dojo_recovery_actors[3]{};
static bool dojo_teacher(uint32_t id){return (id>=1000001&&id<=1000012)||id==1000019||id==1000020;}
static void dojo_register_recovery(uintptr_t actor,int placement,uint32_t logical){
 for(int i=0;i<3;++i){auto native=endless::boss(last_written[i]);
  if(native&&native->placement==static_cast<uint32_t>(placement)){
   dojo_recovery_actors[i]={};
   auto row=get<uintptr_t>(actor+0x1688);
   if(dojo_teacher(logical)&&actor&&row&&get<int>(row+0x10)==0)
    dojo_recovery_actors[i]={actor,row,get<int>(actor)};
   return;
  }
 }
}
// The verified dojo rows have no Dark Realm resistance. Native 7aecb0 uses
// half the normal base recovery rate for these human enemies at this difficulty.
// Hook the natural Ki update rather than the Dark Realm status object: that
// status object is only ticked while a real realm is present.
using DojoKiUpdate=void(__fastcall*)(uintptr_t,float);
static DojoKiUpdate original_dojo_ki_update;
static void __fastcall dojo_ki_update(uintptr_t ki,float dt){
 ++calls;bool adjusted=false;float saved_limit=0;
 if(entry_active&&!stop_requested&&
    (dojo_recovery_actors[0].actor||dojo_recovery_actors[1].actor||dojo_recovery_actors[2].actor)){
  auto actor=get<uintptr_t>(ki);
  for(const auto& candidate:dojo_recovery_actors)if(actor&&candidate.actor==actor){
   if(valid(owner()+0x3470)&&get<int>(owner()+0x21b8)==3&&
      get<uintptr_t>(actor+0x1688)==candidate.row&&get<int>(actor)==candidate.entity&&
      get<uintptr_t>(actor+0x270)+0x40==ki&&get<int>(ki-0x30)!=1){
    float base_rate=get<float>(ki+0x28),limit=get<float>(ki+0x34);
    float realm_rate=base_rate*0.5f;
    // Native recovery limits take the lower rate. Keep stronger slow effects,
    // and do not halve the rate again when a real Dark Realm supplies its cap.
    if(base_rate>0&&(limit<0||limit>realm_rate)){
     saved_limit=limit;put<float>(ki+0x34,realm_rate);adjusted=true;
    }
   }
   break;
  }
 }
 original_dojo_ki_update(ki,dt);
 // The cap belongs to this update only; never leave a modifier on a recycled
// actor, a player, or an actor leaving the custom session.
 if(adjusted)put<float>(ki+0x34,saved_limit);
 --calls;
}
