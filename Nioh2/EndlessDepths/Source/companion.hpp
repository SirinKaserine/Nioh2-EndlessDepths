// Keep the native Depths companion lifecycle, assets, combat AI and retry scripts.
// Only the endless-floor reservation and its preparation-room interaction change.
static constexpr int companion_placement=15312;
static bool companion_forcing=false,companion_invited=false,companion_dead=false;
static bool companion_interaction_latched=false;
static bool companion_was_preparation=false;
static ULONGLONG companion_caption_until=0;
using InvitationText=const wchar_t*(__fastcall*)(uintptr_t,uint32_t);static InvitationText original_invitation_text;
static const wchar_t* __fastcall invitation_text(uintptr_t messages,uint32_t key){
 ++calls;
 // This is the caption key of Suzuka voice 56671, not its audio resource.
 // Suppress it only during our invitation; all other dialogue stays native.
 const wchar_t* result;
 if(key==90630972&&companion_caption_until&&entry_active&&!stop_requested&&GetTickCount64()<companion_caption_until)result=L"";
 else if(key==555871&&!stop_requested&&valid(owner()+0x3470)){
  static thread_local wchar_t floor_label[40];
  if(infinite_mode())wcscpy(floor_label,L"∞");
  else swprintf(floor_label,40,L"第%d阶层",endless::display_floor(session_mode,get<int>(owner()+0x21b4)));
  result=floor_label;
 }
 else result=original_invitation_text(messages,key);
 --calls;return result;
}
static void open_companion_settings();
using PickNpc=int(__fastcall*)(uintptr_t,int);static PickNpc original_pick_npc;
using ReserveNpc=void(__fastcall*)(uintptr_t);static ReserveNpc original_reserve_npc;
using CreateNpc=void(__fastcall*)(uintptr_t);static CreateNpc original_create_npc;
using InteractionPlayer=uint16_t(__fastcall*)(uintptr_t);static InteractionPlayer original_interaction_player;
using CompanionVoice=uint16_t(__fastcall*)(uintptr_t);static CompanionVoice original_companion_voice;
static uintptr_t companion_actor(){
 auto head=get<uintptr_t>(owner()+0x20),node=get<uintptr_t>(head+8);
 for(int i=0;i<128&&node&&node!=head&&!get<uint8_t>(node+0x19);++i){
  int id=get<int>(node+0x20);if(id==companion_placement){auto actor=get<uintptr_t>(node+0x30);
   return get<int>(get<uintptr_t>(actor+0x1688))==528149?actor:0;}
  node=get<uintptr_t>(node+(id<companion_placement?0x10:0));
 }return 0;
}
static bool companion_preparation(){
 auto o=owner(),m=o+0x3470;
 if(stop_requested||!valid(m)||get<int>(o+0x21b8)!=3||get<int>(m+0x798)>=0||get<uint8_t>(o+0x33e3))return false;
 auto player=get<uintptr_t>(base+0x1e661d0),stats=get<uintptr_t>(player+0x270);
 return player&&get<uintptr_t>(stats)==player&&get<int>(stats+0x10)!=1;
}
static uintptr_t companion_temp(int index){
 auto inv=get<uintptr_t>(base+0x1e66418);int slot=get<int>(inv+0x79500);
 return inv&&slot>=0&&slot<3&&index>=0&&index<90?inv+slot*0x21330+0x55d10+index*12:0;
}
static bool companion_set_temp(int index,uint8_t value){
 auto p=companion_temp(index);if(!p)return false;
 if(get<uint8_t>(p)!=value){put<uint8_t>(p,value);put<uint32_t>(p+8,get<uint32_t>(p+8)+1);
  reinterpret_cast<void(__fastcall*)(uint8_t)>(base+0x1086060)((uint8_t)index);}
 return true;
}
static void companion_new_life(){
 companion_invited=false;companion_interaction_latched=false;
 companion_set_temp(10,0);companion_set_temp(11,0);
}
static bool companion_invite(){
 auto actor=companion_actor();if(!companion_preparation()||!actor||!get<uint8_t>(actor+0x520)||!companion_temp(10))return false;
 if(companion_invited)return true;
 // The native state watcher resets weight, enables ally AI and handles the descent.
 if(!companion_set_temp(10,1))return false;
 companion_invited=true;
 // Verified Suzuka greeting from the native Depths companion script. Reuse
 // the installed game's voice in its selected language; no bundled audio.
 companion_caption_until=GetTickCount64()+5000;
 reinterpret_cast<void(__fastcall*)(int,uintptr_t,bool,bool,bool)>(base+0xcaac80)(56671,actor,false,false,false);
 reinterpret_cast<void(__fastcall*)(const wchar_t*,float,bool)>(base+0xcaacc0)(L"真拿你没办法。",4.0f,false);
 event("suzuka_invitation_voice",56671,get<int>(actor));
 event("suzuka_invited",actor);return true;
}
static int __fastcall pick_npc(uintptr_t m,int floor){
 ++calls;int result=companion_forcing?companion_placement:original_pick_npc(m,floor);--calls;return result;
}
static void __fastcall reserve_npc(uintptr_t m){
 ++calls;
 if(valid(m)&&!stop_requested){
  int blessing=3;uintptr_t old[3];memcpy(old,(void*)(owner()+0x33e8),sizeof old);
  uintptr_t temporary[3]={(uintptr_t)&blessing,(uintptr_t)(&blessing+1),(uintptr_t)(&blessing+1)};
  memcpy((void*)(owner()+0x33e8),temporary,sizeof temporary);companion_forcing=true;
  original_reserve_npc(m);
  companion_forcing=false;memcpy((void*)(owner()+0x33e8),old,sizeof old);
  companion_new_life();event("suzuka_reserved",get<uint8_t>(m+0x7c0));
 }else original_reserve_npc(m);
 --calls;
}
static void __fastcall create_npc(uintptr_t m){
 ++calls;bool enabled=valid(m)&&!stop_requested;
 if(enabled){
  companion_new_life();companion_dead=false;
  // Verified clear ground beside the shrine in the cave crucible (mission 7600).
  // Other native layouts keep their own valid companion preparation point.
  float x=get<float>(m+0x760);
  if(x>19000&&x<19250){const float point[4]={20105.85f,517.79f,13410.0f,110.0f};memcpy((void*)(m+0x760),point,sizeof point);}
 }
 original_create_npc(m);
 if(enabled){auto actor=companion_actor();if(actor){put<uint8_t>(actor+0x520,1);event("suzuka_prepared",actor);}}
 --calls;
}
static void companion_tick(){
 if(!valid(owner()+0x3470)||get<int>(owner()+0x21b8)!=3){companion_invited=false;companion_dead=false;companion_interaction_latched=false;companion_was_preparation=false;return;}
 auto player=get<uintptr_t>(base+0x1e661d0),stats=get<uintptr_t>(player+0x270);
 if(!player||get<uintptr_t>(stats)!=player)return;
 bool dead=get<int>(stats+0x10)==1;
 if(dead&&!companion_dead){
  companion_new_life();auto actor=companion_actor();
  if(actor)reinterpret_cast<void(__fastcall*)(uintptr_t,bool)>(base+0x7f9bd0)(actor,false);
  event("suzuka_invitation_cleared_on_death",actor);
 }
 companion_dead=dead;
 bool preparation=companion_preparation();
 if(!preparation){
  if(companion_was_preparation){auto actor=companion_actor(),interaction=get<uintptr_t>(actor+0xa0);if(interaction)put<uint8_t>(interaction+0x28,0);}
  companion_was_preparation=false;companion_interaction_latched=false;return;
 }
 auto actor=companion_actor(),motion=get<uintptr_t>(get<uintptr_t>(player+0x260)+8);
 bool interacting=actor&&get<uintptr_t>(motion+0x410)==actor;
 if(!interacting)companion_interaction_latched=false;
 // The interaction script normally disappears after invitation. Keep the prompt
 // usable upstairs so the same companion still permits pool changes before descent.
 companion_was_preparation=preparation;
 if(preparation&&actor){
  auto interaction=get<uintptr_t>(actor+0xa0);if(interaction){
   put<uint8_t>(interaction+0x28,1);
   // Same native "Talk" prompt key as the dock guide (script 000335).
   put<uint32_t>(interaction+0x54,0x228ee15);
  }
  if(interacting&&!companion_interaction_latched){companion_interaction_latched=true;open_companion_settings();}
 }
}
static uint16_t __fastcall interaction_player(uintptr_t vm){
 ++calls;
 if(companion_preparation()){
  alignas(16) unsigned char args[0x110]{};int index=0;
  reinterpret_cast<void(__fastcall*)(void*,uintptr_t)>(base+0x10f60b0)(args,vm);
  auto placement=reinterpret_cast<int(__fastcall*)(void*,const int*)>(base+0x10f6420)(args,&index);
  if(placement==companion_placement){
   companion_tick();bool no=false;
   // Opening settings must not also execute the native automatic invitation.
   reinterpret_cast<void(__fastcall*)(void*,const bool*)>(base+0x10f6550)(args,&no);
   auto result=get<uint16_t>((uintptr_t)args+0x10c);--calls;return result;
  }
 }
 auto result=original_interaction_player(vm);--calls;return result;
}
static uint16_t __fastcall companion_voice(uintptr_t vm){
 ++calls;
 if(companion_preparation()){
  alignas(16) unsigned char args[0x110]{};int index=1;
  reinterpret_cast<void(__fastcall*)(void*,uintptr_t)>(base+0x10f60b0)(args,vm);
  auto placement=reinterpret_cast<int(__fastcall*)(void*,const int*)>(base+0x10f6420)(args,&index);
  if(placement==companion_placement){auto result=get<uint16_t>((uintptr_t)args+0x10c);--calls;return result;}
 }
 auto result=original_companion_voice(vm);--calls;return result;
}
