// Use the native land body only; the main mission's sea body and kani scripts
// are never created. Intercept its departure sequence before animation starts.
static bool endless_uminyudo(uintptr_t actor){
 auto o=owner();if(stop_requested||!valid(o+0x3470)||get<int>(o+0x21b8)!=3||!actor)return false;
 if(get<uint32_t>(get<uintptr_t>(actor+0x1688))!=391531)return false;
 auto st=get<uintptr_t>(actor+0x270);
 if(get<uintptr_t>(st)!=actor||get<int>(st+0x10)==1||get<int64_t>(st+0x20)<=0)return false;
 auto b=get<uintptr_t>(o+0x3470+0x780),e=get<uintptr_t>(o+0x3470+0x788);
 if(e-b!=3*0x38)return false;
 for(auto g=b;g<e;g+=0x38){auto ent=get<uintptr_t>(g+8);
  if(get<int>(g)==3&&get<uintptr_t>(ent+8)==actor&&endless::logical_id(boss_aliases,get<uint32_t>(ent+0x20))==1000018)return true;
 }
 return false;
}
using BeginMotion=bool(__fastcall*)(uintptr_t,int,uintptr_t);static BeginMotion original_begin_motion;
static bool __fastcall begin_motion(uintptr_t motion,int action,uintptr_t banks){
 ++calls;
 if(action>=3168&&action<=3171){
  auto actor=get<uintptr_t>(motion+0x50);
  if(endless_uminyudo(actor)){
   auto st=get<uintptr_t>(actor+0x270);
   reinterpret_cast<void(__fastcall*)(uintptr_t)>(base+0x7f8d20)(st+0x40);
   // 3167 is the native ordinary Ki-exhaustion recovery. Its animation event
   // restores Ki at the proper time, instead of an immediate refill/attack.
   event("uminyudo_departure_replaced",action,3167,get<int64_t>(st+0x20));
   action=3167;
  }
 }
 auto result=original_begin_motion(motion,action,banks);--calls;return result;
}
