// Native confirmation and motion clock, restricted to return items in an explicit infinite session.
static bool fast_travel_item(int id){return id==0xcbef||id==0xf774||id==0xb70a||id==0x1817;}
static void remember_shrine_opponent(int item){
 if((item!=0xcbef&&item!=0xf774)||!revenge_enabled||!encounter_actor||!encounter_boss)return;
 auto stats=get<uintptr_t>(encounter_actor+0x270);
 if(stats&&get<uintptr_t>(stats)==encounter_actor&&get<int>(stats+0x10)!=1){
  revenge_pending=encounter_boss;event("revenge_shrine_return",encounter_boss);
 }
}
static bool fast_travel_allowed(){
 if(!infinite_mode()||stop_requested)return false;
 auto o=owner();return valid(o+0x3470)&&(get<int>(o+0x21b8)==1||get<int>(o+0x21b8)==3);
}
using CommonWindowOpen=void(__fastcall*)(uintptr_t,uintptr_t);static CommonWindowOpen original_common_window_open;
static ULONGLONG pending_travel_confirm=0;
static thread_local int requested_travel_item=0;
static void fast_travel_tick();
using ReturnRequest=bool(__fastcall*)(uintptr_t,int,int,int,bool);static ReturnRequest original_return_request;
static bool __fastcall return_request(uintptr_t motion,int item,int slot,int count,bool flag){
 ++calls;auto previous=requested_travel_item;
 requested_travel_item=fast_travel_item(item)&&get<uintptr_t>(motion+0x50)==get<uintptr_t>(base+0x1e661d0)?item:0;
 auto result=original_return_request(motion,item,slot,count,flag);
 if(requested_travel_item&&pending_travel_confirm)fast_travel_tick();
 requested_travel_item=previous;--calls;return result;
}
static void __fastcall common_window_open(uintptr_t description,uintptr_t context){
 ++calls;
 // Item request fills motion+470 AFTER opening this dialog. Defer its native
 // Yes callback until the item request returns; never use half-built arguments.
 if(requested_travel_item&&(uintptr_t)__builtin_return_address(0)==base+0x8a62a3&&fast_travel_allowed()&&
    get<int>(description)==2&&get<uintptr_t>(description+0x48)==base+0x8a37c0){
  pending_travel_confirm=GetTickCount64();event("travel_prompt_suppressed");
 }else original_common_window_open(description,context);
 --calls;
}
using CommonWindowTick=void(__fastcall*)(uintptr_t,uintptr_t);static CommonWindowTick original_common_window_tick;
static void lifecycle_tick();
static void fast_travel_tick(){
 if(pending_travel_confirm){
  auto player=get<uintptr_t>(base+0x1e661d0),motion=get<uintptr_t>(get<uintptr_t>(player+0x260)+8);
  int item=get<int>(motion+0x474);
  if(!fast_travel_allowed()||GetTickCount64()-pending_travel_confirm>1000)pending_travel_confirm=0;
  else if(get<uint8_t>(motion+0x470)&&fast_travel_item(item)){
   pending_travel_confirm=0;
   remember_shrine_opponent(item);
   reinterpret_cast<void(__fastcall*)(int)>(base+0x8a37c0)(0);
   event("travel_no_prompt_confirmed",item);
  }
 }
}
static void __fastcall common_window_tick(uintptr_t window,uintptr_t context){
 ++calls;
 lifecycle_tick();fast_travel_tick();
 if(get<int>(window+0x78)==2&&window==get<uintptr_t>(get<uintptr_t>(base+0x1e66400)+0x308)&&
    get<int>(window+0x90)==2&&get<uintptr_t>(window+0xd8)==base+0x8a37c0&&fast_travel_allowed()){
  auto player=get<uintptr_t>(base+0x1e661d0),motion=get<uintptr_t>(get<uintptr_t>(player+0x260)+8);
  int item=get<int>(motion+0x474);
  if(player&&get<int>(player)==100&&get<uint8_t>(motion+0x470)&&fast_travel_item(item)){
   remember_shrine_opponent(item);
   put<int>(window+0x2c0,0);
   // Native close calls the original item callback exactly once after its close animation.
   reinterpret_cast<void(__fastcall*)(uintptr_t,bool)>(base+0xe9b8b0)(window,false);
   event("travel_auto_confirm",item);
  }
 }
 original_common_window_tick(window,context);--calls;
}
using MotionSpeed=float(__fastcall*)(uintptr_t);static MotionSpeed original_motion_speed;
static float __fastcall motion_speed(uintptr_t motion){
 ++calls;
 if(!entry_active||stop_requested){auto speed=original_motion_speed(motion);--calls;return speed;}
 bool accelerate=false;int item=get<int>(motion+0x448);
 if(fast_travel_item(item)&&fast_travel_allowed()&&get<uintptr_t>(motion+0x50)==get<uintptr_t>(base+0x1e661d0)){
  int action=get<int>(get<uintptr_t>(motion+0x58));
  accelerate=((item==0xcbef||item==0xf774)&&action==41)||((item==0xb70a||item==0x1817)&&action==1177);
 }
 // The native speed getter feeds BOTH animation playback and action timing.
 // Scaling only the clock delta leaves the visible animation at normal speed.
 auto speed=original_motion_speed(motion);--calls;return accelerate?speed*4.0f:speed;
}
