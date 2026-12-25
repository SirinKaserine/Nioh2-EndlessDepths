// Native Lingming Dan capacity includes the character's Underworld upgrades.
static void refill_medicine(){
 auto inv=get<uintptr_t>(base+0x1e66418),data=get<uintptr_t>(base+0x1e19c68);
 auto table=get<uintptr_t>(get<uintptr_t>(data+0x20)+0x428);if(!inv||!table)return;
 auto definition=reinterpret_cast<uintptr_t(__fastcall*)(uintptr_t,int)>(base+0x7b9d30)(table,42859);
 if(!definition||get<int>(definition)!=42859)return;
 int cap=reinterpret_cast<int(__fastcall*)(uintptr_t,bool)>(base+0x8d42e0)(definition,false);
 if(cap<1||cap>100)return;
 static uintptr_t cached_inv=0,cached_row=0;
 if(cached_inv!=inv||get<uint16_t>(cached_row)!=42859){
  cached_inv=inv;cached_row=0;
  for(int i=0;i<400;++i){auto row=inv+0x105d70+i*0x88;if(get<uint16_t>(row)==42859){cached_row=row;break;}}
 }
 if(!cached_row)return;int before=get<uint16_t>(cached_row+4),after=std::min(cap,before+2);
 if(before<cap&&after>before){reinterpret_cast<void(__fastcall*)(uintptr_t,int)>(base+0xc4d030)(cached_row,after);event("medicine_refilled",before,after,cap);}
}
static uintptr_t lightning_actor=0,lightning_buff=0;
static float lightning_original_remaining=0,lightning_original_max=0;
static ULONGLONG lightning_owned_since=0,lightning_next_check=0;
static uintptr_t lightning_status(uintptr_t stats){
 auto manager=stats+0x1518,head=get<uintptr_t>(manager+0x258);
 for(uint32_t key:{0x10012u,0x12u}){
  auto node=get<uintptr_t>(head+8);
  for(int depth=0;depth<32&&node&&node!=head&&!get<uint8_t>(node+0x19);++depth){
   auto value=get<uint32_t>(node+0x20);
   if(value==key){auto buff=get<uintptr_t>(node+0x28);return get<uintptr_t>(buff)==base+0x15526a8&&get<int>(buff+0x70)==3?buff:0;}
   node=get<uintptr_t>(node+(value<key?0x10:0));
  }
 }
 return 0;
}
static void release_lightning(){
 auto player=get<uintptr_t>(base+0x1e661d0),stats=get<uintptr_t>(player+0x270);
 if(lightning_buff&&player==lightning_actor&&get<uintptr_t>(stats)==player&&lightning_status(stats)==lightning_buff){
  float elapsed=(GetTickCount64()-lightning_owned_since)*0.06f;
  put<float>(lightning_buff+0x20,std::max(0.f,lightning_original_remaining-elapsed));
  put<float>(lightning_buff+0x24,lightning_original_max);event("infinite_lightning_released");
 }
 lightning_actor=0;lightning_buff=0;lightning_next_check=0;
}
static void lightning_tick(){
 auto now=GetTickCount64();if(!stop_requested&&now<lightning_next_check)return;
 bool enabled=infinite_mode()&&!stop_requested&&valid(owner()+0x3470)&&get<int>(owner()+0x21b8)==3;
 if(!enabled){if(lightning_buff)release_lightning();return;}
 lightning_next_check=now+500;
 auto player=get<uintptr_t>(base+0x1e661d0),stats=get<uintptr_t>(player+0x270);
 if(get<int>(player)!=100||get<uintptr_t>(stats)!=player||get<int>(stats+0x10)==1){lightning_actor=0;lightning_buff=0;return;}
 auto buff=lightning_status(stats);bool created=false;
 if(!buff){
  // Original Lightningstop Talisman: element 3, status 18, strength 40.
  auto manager=stats+0x1518;
  auto candidate=reinterpret_cast<uintptr_t(__fastcall*)(uintptr_t,float,int,int)>(base+0x7a61e0)(manager,3600.f,3,40);
  if(!candidate)return;
  reinterpret_cast<bool(__fastcall*)(uintptr_t,int,uintptr_t,int,uintptr_t,bool,float)>(base+0x7b0510)(manager,18,candidate,0,0,false,1.f);
  buff=lightning_status(stats);created=true;if(!buff){event("infinite_lightning_not_registered");return;}
 }
 if(buff!=lightning_buff||player!=lightning_actor){
  lightning_buff=buff;lightning_actor=player;lightning_owned_since=now;
  lightning_original_remaining=created?0.f:get<float>(buff+0x20);
  lightning_original_max=created?0.f:get<float>(buff+0x24);
  event("infinite_lightning_active",created,get<int>(buff+0x74));
 }
 // Two bounded checks per second. No scene scan and no repeated buff allocation.
 put<float>(buff+0x20,std::max(3600.f,get<float>(buff+0x20)));
 put<float>(buff+0x24,std::max(3600.f,get<float>(buff+0x24)));
}
