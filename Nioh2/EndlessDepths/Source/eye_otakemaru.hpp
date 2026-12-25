// Only the explicitly selected Eye of the Beholder encounter uses this policy.
static uintptr_t eye_actor_parent(uintptr_t actor){
 if(!actor)return 0;
 auto ch=get<uint32_t>(get<uintptr_t>(actor+0x1688));
 uintptr_t parent=actor;
 if(ch==738415||ch==591072||ch==937825){
  auto motion=get<uintptr_t>(get<uintptr_t>(actor+0x260)+8);
  parent=get<uintptr_t>(motion+0x740);
 }else if(ch!=496029)return 0;
 return parent;
}
static uintptr_t eye_parent_for(uintptr_t actor){
 auto parent=eye_actor_parent(actor);if(!parent)return 0;
 if(!valid(owner()+0x3470)||get<int>(owner()+0x21b8)!=3)return 0;
 auto m=owner()+0x3470,b=get<uintptr_t>(m+0x780),e=get<uintptr_t>(m+0x788);
 if(e-b!=3*0x38)return 0;
 for(int i=0;i<3;++i){auto ent=get<uintptr_t>(b+i*0x38+8);
  if(get<uintptr_t>(ent+8)==parent&&endless::logical_id(boss_aliases,get<uint32_t>(ent+0x20))==1000017)return parent;
 }
 return 0;
}
struct EyeHealth {
 uintptr_t actor=0;int64_t cap=0;
 float ki_cap=0;bool forms_initialized=false;
 float form_frames=0,neutral_frames=0;int pending_form=-1;int64_t transition_hp=0;
 bool finishing=false;
 uintptr_t bodies[4]{};
 float hp_unit=0,ki_unit=0;uint64_t discover_after=0;
};
static EyeHealth eye_health[3]{};
static thread_local unsigned eye_creation_depth=0;
static int64_t eye_health_cap(uintptr_t actor){
 if(!actor||!entry_active||stop_requested||eye_creation_depth)return 0;
 // Most AI/stat queries target the already initialized four bodies. Compare
 // cached identities first instead of querying character/parent components
 // through ReadProcessMemory for every native AI expression.
 bool discovering=false;
 for(const auto& state:eye_health)if(state.actor){
  if(!state.forms_initialized){discovering=true;continue;}
  for(auto body:state.bodies)if(body==actor){
   // Native actor addresses can be recycled. Retain the character/parent
   // check on cache hits; an old child's address must not cap a later boss.
   return eye_actor_parent(actor)==state.actor&&valid(owner()+0x3470)&&get<int>(owner()+0x21b8)==3?state.cap:0;
  }
 }
 if(!discovering)return 0;
 bool registered=false;for(const auto& state:eye_health)if(state.actor){registered=true;break;}
 if(!registered)return 0;
 // Native spawn recalculates HP before publishing its group actor pointer.
 // The creation record already identifies it and its children at that point.
 auto parent=eye_actor_parent(actor);if(!parent)return 0;
 for(const auto& state:eye_health)if(state.actor==parent&&valid(owner()+0x3470)&&get<int>(owner()+0x21b8)==3)return state.cap;
 return 0;
}
static float eye_stat_factor(uintptr_t actor,bool ki){
#ifdef ENDLESS_COOP_BATTLE
 return coop_factor(get<uintptr_t>(actor+0x270),ki);
#else
 (void)actor;(void)ki;return 1.f;
#endif
}
using RecalculateStats=void(__fastcall*)(uintptr_t);static RecalculateStats original_recalculate_stats;
static void __fastcall recalculate_stats(uintptr_t stats){
 // Each body's native multiplier is normalized once at creation. Do not
 // overwrite the native result: party-size compensation arrives AFTER spawn.
 ++calls;original_recalculate_stats(stats);--calls;
}
static void eye_initialize_forms(EyeHealth& state){
 if(state.forms_initialized||!state.actor||state.cap<=0||state.ki_cap<=0)return;
 auto now=GetTickCount64();if(now<state.discover_after)return;state.discover_after=now+100;
 uintptr_t bodies[4]={state.actor,0,0,0};
 // Native Otakemaru's controller uses this bounded three-child accessor.
 // No repeated scan over every character in the scene while loading.
 auto special=get<uintptr_t>(state.actor+0x450);if(get<uintptr_t>(special)!=state.actor)return;
 for(int i=0;i<3;++i)bodies[i+1]=reinterpret_cast<uintptr_t(__fastcall*)(uintptr_t,int)>(base+0x7b75e0)(special,i);
 for(auto actor:bodies){auto stats=get<uintptr_t>(actor+0x270);
  if(!actor||get<uintptr_t>(stats)!=actor||get<int>(stats+0x10)==1||get<float>(stats+0x4c)<=0)return;
 }
 auto parent_stats=get<uintptr_t>(state.actor+0x270);
 auto parent_max=get<int64_t>(parent_stats+0x18),parent_hp=get<int64_t>(parent_stats+0x20);
 double fraction=parent_max>0?std::clamp(double(parent_hp)/parent_max,0.0,1.0):0;
 // Derive each child's native multiplier from the same SOLO-equivalent
 // parent value. Each body's own native 2/3-player factor may arrive later.
 for(int i=1;i<4;++i){auto actor=bodies[i],stats=get<uintptr_t>(actor+0x270);
  original_recalculate_stats(stats);
  auto ki=get<float>(stats+0x4c);auto hp=get<int64_t>(stats+0x18);
  if(ki<=0||hp<=0)return;
  float target_hp=state.hp_unit*eye_stat_factor(actor,false),target_ki=state.ki_unit*eye_stat_factor(actor,true);
  put<float>(stats+0x1854,get<float>(stats+0x1854)*target_hp/static_cast<float>(hp));
  put<float>(stats+0x1858,get<float>(stats+0x1858)*target_ki/ki);
  original_recalculate_stats(stats);
  put<int64_t>(stats+0x20,int64_t(get<int64_t>(stats+0x18)*fraction));
  reinterpret_cast<void(__fastcall*)(uintptr_t)>(base+0x7eb380)(stats+0x40);
  event("eye_form_stats_initialized",get<int>(actor),get<int64_t>(stats+0x18),(int)get<float>(stats+0x4c));
 }
 memcpy(state.bodies,bodies,sizeof bodies);
 state.forms_initialized=true;event("eye_forms_initialized",state.actor,state.cap,(int)state.ki_cap);
}
static void eye_register_health(uintptr_t actor,int64_t cap,int placement){
 for(int i=0;i<3;++i){auto native=endless::boss(last_written[i]);if(native&&native->placement==static_cast<uint32_t>(placement)){
  auto stats=get<uintptr_t>(actor+0x270);eye_health[i]={actor,cap,get<float>(stats+0x4c)};
  eye_health[i].hp_unit=float(cap)/eye_stat_factor(actor,false);
  eye_health[i].ki_unit=eye_health[i].ki_cap/eye_stat_factor(actor,true);
  eye_initialize_forms(eye_health[i]);break;
 }}
}
static void eye_sync_health_impl(){
 if(!entry_active||stop_requested)return;
 // Discover the four bodies once. Validate their identities and parent on
 // each use; reset_observation clears the cache on death/recycle/pool change.
 // Every other actor in the scene is irrelevant to this health policy.
 for(auto& state:eye_health){
  if(!state.actor||state.forms_initialized||eye_parent_for(state.actor)!=state.actor)continue;
  eye_initialize_forms(state);
 }
}
static void eye_sync_health(){
#ifdef ENDLESS_PROFILE
 LARGE_INTEGER begin{},end{},frequency{};QueryPerformanceCounter(&begin);
 auto reads=profile_reads;eye_sync_health_impl();QueryPerformanceCounter(&end);
 static uint64_t total=0,total_reads=0,count=0;
 total+=end.QuadPart-begin.QuadPart;total_reads+=profile_reads-reads;
 if(++count==600){QueryPerformanceFrequency(&frequency);event("eye_sync_profile_us",total*1000000/frequency.QuadPart/count,total_reads/count,count);total=total_reads=count=0;}
#else
 eye_sync_health_impl();
#endif
}
static int eye_action(uintptr_t actor){
 auto motion=get<uintptr_t>(get<uintptr_t>(actor+0x260)+8);
 return get<int>(get<uintptr_t>(motion+0x58));
}
static void eye_combat_tick(float dt){
 bool registered=false;for(const auto& state:eye_health)if(state.actor){registered=true;break;}if(!registered)return;
 auto o=owner();if(stop_requested||!valid(o+0x3470)||get<int>(o+0x21b8)!=3||get<uint8_t>(o+0x33e3)==0)return;
 auto player=get<uintptr_t>(base+0x1e661d0),player_stats=get<uintptr_t>(player+0x270);
 if(get<uintptr_t>(player_stats)!=player||get<int>(player_stats+0x10)==1)return;
 for(auto& state:eye_health){
  auto actor=state.actor;if(!actor||eye_parent_for(actor)!=actor)continue;
#ifdef ENDLESS_COOP_BATTLE
  // The native simulation owner can be a guest. Steam room ownership is
  // not actor authority. Never run an independent rotation on a replica.
  if(!coop_simulates_actor(actor)){state.form_frames=state.neutral_frames=0;state.pending_form=-1;continue;}
#endif
  auto stats=get<uintptr_t>(actor+0x270),combat=get<uintptr_t>(actor+0x260),special=get<uintptr_t>(actor+0x450);
  if(get<uintptr_t>(stats)!=actor||get<uintptr_t>(combat)!=actor||get<uintptr_t>(special)!=actor||get<int>(stats+0x10)==1)continue;
  auto hp=get<int64_t>(stats+0x20);if(hp<=0||state.finishing)continue;
  // Native Otakemaru retains 1 HP until his finishing grapple. Hand control
  // back to that native ending once; never mark him dead or count a form.
  if(hp==1){
   state.finishing=true;
   reinterpret_cast<void(__fastcall*)(uintptr_t,int,bool)>(base+0x8923e0)(combat,0,false);
   event("eye_finisher_ready",actor,hp);continue;
  }
  int form=get<int>(special+0xc);
  if(state.pending_form>=0){
   if(form==state.pending_form){
    event("eye_form_confirmed",form,state.transition_hp,hp);state.pending_form=-1;
   }else continue;
  }
  // This update uses native 60 Hz frame units (300 = the existing 5 s wait).
  if(dt>0&&dt<=10)state.form_frames+=dt;
  if(state.form_frames<1200||form<0||form>2)continue;
  // The parent is invisible while a child attacks. Checking only the parent
  // allowed the old 20-second timer to interrupt any child attack/stagger.
  // The timer now queues a request; wait for the visible body's neutral
  // locomotion (8), never a numbered combat/recovery/grapple action. There
  // is deliberately no timeout that forces a swap in the middle of a move.
  uintptr_t active=0;int visible=0;
  for(int i=1;i<4;++i){auto child=state.bodies[i];
   if(child&&eye_actor_parent(child)==actor&&get<float>(get<uintptr_t>(child+0x20)+0xdc)>.99f){active=child;++visible;}
  }
  auto child_stats=get<uintptr_t>(active+0x270);
  bool neutral=visible==1&&eye_action(active)==8&&eye_action(player)<10000&&eye_action(actor)<10000&&
   get<uintptr_t>(child_stats)==active&&get<int>(child_stats+0x10)!=1&&get<float>(child_stats+0x48)>0;
  if(!neutral){state.neutral_frames=0;continue;}
  if(dt>0&&dt<=10)state.neutral_frames+=dt;
  if(state.neutral_frames<3)continue;
  auto motion=get<uintptr_t>(combat+8);if(get<uintptr_t>(motion+0x50)!=actor)continue;
  int next=(form+1)%3;state.form_frames=0;state.neutral_frames=0;state.pending_form=next;state.transition_hp=hp;
  event("eye_rotation_safe_boundary",get<int>(active),eye_action(active),eye_action(player));
  reinterpret_cast<void(__fastcall*)(uintptr_t,int)>(base+0x8ab770)(motion,177+next);
  event("eye_form_rotation",form,next,hp);
 }
}
using AIValue=int(__fastcall*)(uintptr_t,int);static AIValue original_ai_value;
static int __fastcall ai_value(uintptr_t ai,int key){
 ++calls;
 // Both native raw HP (69) and HP percent (71) can choose phase transitions.
 // Keep only those AI inputs at full health; real HP, gauges and the finishing
 // grapple remain independent. The explicit timer rotates the three forms.
 if((key==69||key==71)&&!stop_requested&&entry_active){
  auto actor=get<uintptr_t>(get<uintptr_t>(ai+0x10));
  if(eye_health_cap(actor)>0){
   auto stats=get<uintptr_t>(actor+0x270);auto maximum=get<int64_t>(stats+0x18),hp=get<int64_t>(stats+0x20);
   if(maximum>0){
    static unsigned logged=0;unsigned bit=key==69?1u:2u;
    if(!(logged&bit)){event("eye_native_ai_health_query",get<int>(actor),key,hp);logged|=bit;}
    auto result=hp>0?(key==69?static_cast<int>(maximum):100):0;
    --calls;return result;
   }
  }
 }
 auto result=original_ai_value(ai,key);--calls;return result;
}
