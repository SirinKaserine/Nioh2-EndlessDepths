// Bounded native companion spawn probe. Only runs after its explicit event.
static HANDLE spawn_event;static bool force_suzuka=false,npc_pending=false;
static ULONGLONG npc_deadline;static float npc_position[4]{};
using PickNpc=int(__fastcall*)(uintptr_t,int);static PickNpc original_pick_npc;
static int __fastcall pick_npc(uintptr_t m,int floor){return force_suzuka?15312:original_pick_npc(m,floor);}
static uintptr_t find_npc(uintptr_t o){
 auto head=get<uintptr_t>(o+0x20),node=get<uintptr_t>(head+8);
 for(int i=0;i<128&&node&&node!=head&&!get<uint8_t>(node+0x19);++i){
  auto id=get<int>(node+0x20);if(id==15312)return get<uintptr_t>(node+0x30);
  node=get<uintptr_t>(node+(id<15312?0x10:0));
 }return 0;
}
static bool npc_setup_script(uintptr_t o){
 auto context=get<uintptr_t>(get<uintptr_t>(o+8)+0x18);if(!context||!get<uintptr_t>(context+0x468))return false;
 alignas(16) unsigned char desc[0x50]{};memcpy(desc+8,&context,8);*reinterpret_cast<uint16_t*>(desc+0x10)=0x100;desc[0x48]=1;
 auto vm=reinterpret_cast<uintptr_t(__fastcall*)(void*,uintptr_t)>(base+0x10f60f0)(desc,0);if(!vm)return false;
 reinterpret_cast<void(__fastcall*)(uintptr_t,uintptr_t)>(base+0x10f65f0)(vm,base+0x15ee5c0);
 bool found=reinterpret_cast<bool(__fastcall*)(uintptr_t,const char*,int)>(base+0x10f66c0)(vm,"setup_coop_npc",0);
 if(found)reinterpret_cast<bool(__fastcall*)(uintptr_t)>(base+0x10f6730)(vm);
 reinterpret_cast<void(__fastcall*)(uintptr_t)>(base+0x10f6340)(vm);return found;
}
static void npc_tick(uintptr_t m){
 auto o=get<uintptr_t>(base+0x1e19c90);bool requested=WaitForSingleObject(spawn_event,0)==WAIT_OBJECT_0;
 bool allowed=o&&m==o+0x3470&&get<int>(o+0x21b4)==134&&get<int>(o+0x21b8)==3&&get<int>(o+0x1d40)==0&&get<int>(m+0x798)<0&&get<uint8_t>(o+0x33e3)==0;
 if(!allowed){if(requested)event("npc_spawn_wrong_scene");npc_pending=false;return;}
 if(requested){
  if(npc_pending||get<uint8_t>(m+0x7c0)||get<uintptr_t>(m+0x7a8)!=get<uintptr_t>(m+0x7b0)){event("npc_already_reserved");return;}
  int blessing=3;uintptr_t old[3];memcpy(old,(void*)(o+0x33e8),sizeof old);
  uintptr_t temp[3]={(uintptr_t)&blessing,(uintptr_t)(&blessing+1),(uintptr_t)(&blessing+1)};
  memcpy((void*)(o+0x33e8),temp,sizeof temp);force_suzuka=true;
  reinterpret_cast<void(__fastcall*)(uintptr_t)>(base+0x96dfa0)(m);
  force_suzuka=false;memcpy((void*)(o+0x33e8),old,sizeof old);
  if(!get<uint8_t>(m+0x7c0)){event("npc_reservation_failed");return;}
  reinterpret_cast<void(__fastcall*)(uintptr_t)>(base+0x9836b0)(m);
  auto player=get<uintptr_t>(base+0x1e661d0);memcpy(npc_position,(void*)(player+0xf0),12);npc_position[0]-=150;npc_position[1]+=20;npc_position[2]+=180;npc_position[3]=110;
  npc_pending=true;npc_deadline=GetTickCount64()+30000;event("npc_load_requested",15312);
 }
 if(npc_pending){
  if(GetTickCount64()>npc_deadline){npc_pending=false;event("npc_load_timeout");return;}
  auto tables=get<uintptr_t>(get<uintptr_t>(base+0x1e19c68)+0x38);
  auto row=reinterpret_cast<uintptr_t(__fastcall*)(uintptr_t,int)>(base+0x68fd30)(tables,15312);
  if(!row||get<int>(row)!=528149||!reinterpret_cast<bool(__fastcall*)(int,uintptr_t)>(base+0x987450)(15312,row))return;
  npc_pending=false;memcpy((void*)(m+0x760),npc_position,16);
  reinterpret_cast<void(__fastcall*)(uintptr_t)>(base+0x96dc30)(m);
  auto actor=find_npc(o);event("npc_created",actor,actor?get<int>(get<uintptr_t>(actor+0x1688)):0);
  if(actor){*reinterpret_cast<uint8_t*>(actor+0x520)=1;bool ok=npc_setup_script(o);event("npc_setup_script",actor,ok);}
 }
}
