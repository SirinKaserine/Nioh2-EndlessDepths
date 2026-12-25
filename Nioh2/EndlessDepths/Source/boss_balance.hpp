// Each logical boss has one native Depths scaling row, independent of the
// encounter slot borrowed to support duplicates or additional characters.
using PlacementLookup=uintptr_t(__fastcall*)(uintptr_t,int);static PlacementLookup original_placement_lookup;
using CreatePlacement=uintptr_t(__fastcall*)(uintptr_t,bool);static CreatePlacement original_create_placement;
static thread_local int eye_creation_placement=-1;
alignas(16) static unsigned char eye_placement_rows[3][0xc4]{};
static int local_guardian_opening(){
 // Same guardian selection as Player::IsSpiritualization{Power,Speed,Magic}
 // in mission 000020. Its three placement rows differ only at +90: 177..179.
 auto inv=get<uintptr_t>(base+0x1e66418),data=get<uintptr_t>(base+0x1e19c68);
 int guardian=get<int>(inv+0x1d7af0);
 if(!guardian&&!get<int>(inv+0x1d7af4))guardian=get<int>(inv+0x1cc5a4);
 auto table=get<uintptr_t>(get<uintptr_t>(data+0x70)+0x428);
 auto row=table?reinterpret_cast<uintptr_t(__fastcall*)(uintptr_t,int)>(base+0x7b9c00)(table,guardian):0;
 int form=row?get<int>(row+0x30):0;return 177+(form>=0&&form<=2?form:0);
}
#ifdef ENDLESS_UNIFIED
static unsigned coop_opening_motion=177;
#endif
static int eye_opening_motion(){
#ifdef ENDLESS_UNIFIED
 if(coop_online())return coop_opening_motion;
#endif
 return local_guardian_opening();
}
static thread_local bool opening_only=false;
static uintptr_t __fastcall placement_lookup(uintptr_t table,int id){
 ++calls;auto result=original_placement_lookup(table,id);
 if(result&&eye_creation_placement==id){
  for(int i=0;i<3;++i){auto native=endless::boss(last_written[i]);
   if(native&&native->placement==static_cast<uint32_t>(id)){
    memcpy(eye_placement_rows[i],(void*)result,0xc4);
    auto clone=(uintptr_t)eye_placement_rows[i];
    // Main-mission behaviour, including the yokai-shift AI pattern. Human
    // carrier placements otherwise supply pattern 0 instead of Otakemaru's 2.
    if(!opening_only){put<int>(clone+0x74,2);put<int>(clone+0x78,4);put<int>(clone+0x7c,20);
    put<int>(clone+0x80,11);put<int>(clone+0x84,0);put<int>(clone+0x88,0);}
    put<int>(clone+0x90,eye_opening_motion());result=clone;break;
   }
  }
 }
 --calls;return result;
}
static uintptr_t __fastcall create_placement(uintptr_t description,bool reset){
 ++calls;const endless::Boss* logical=nullptr;auto placement=get<int>(description+0x18);
 if(valid(owner()+0x3470)&&!stop_requested&&get<int>(owner()+0x21b8)==3){
  for(auto id:last_written){auto native=endless::boss(id);if(native&&native->placement==static_cast<uint32_t>(placement)){
   logical=endless::boss(endless::logical_id(boss_aliases,id));break;}}
 }
 int previous_eye=eye_creation_placement;
 bool creating_eye=logical&&logical->id==1000017;
 bool previous_opening_only=opening_only;
 opening_only=false;
#ifdef ENDLESS_UNIFIED
 opening_only=logical&&logical->id==85&&coop_online();
#endif
 eye_creation_placement=(creating_eye||opening_only)?placement:-1;
 if(creating_eye)++eye_creation_depth;
 auto actor=original_create_placement(description,reset);
 eye_creation_placement=previous_eye;opening_only=previous_opening_only;
 if(logical&&logical->id==1000017)event("eye_otakemaru_created",actor,eye_opening_motion(),placement);
 auto stats=get<uintptr_t>(actor+0x270);
 if(logical&&actor&&get<uintptr_t>(stats)==actor&&get<int>(actor)!=100){
  auto tables=get<uintptr_t>(get<uintptr_t>(base+0x1e19c68)+0x38);
  auto row=original_placement_lookup(tables,placement),canonical=original_placement_lookup(tables,logical->placement);
  if(row&&canonical&&row!=canonical){
   // Preserve native mission/difficulty multipliers, replacing only the borrowed
   // carrier's contribution. Do this after native actor creation/reset.
   for(auto offsets:{std::pair<int,int>{0x58,0x1854},{0x64,0x1858},{0x60,0x1860},{0x68,0x1864}}){
    auto old_scale=get<float>(row+offsets.first),new_scale=get<float>(canonical+offsets.first);
    if(old_scale>0&&new_scale>0)put<float>(stats+offsets.second,get<float>(stats+offsets.second)*new_scale/old_scale);
   }
   put<float>(stats+0x185c,get<float>(stats+0x185c)+get<float>(canonical+0x5c)-get<float>(row+0x5c));
   reinterpret_cast<void(__fastcall*)(uintptr_t)>(base+0x848420)(stats);
  }
  auto hp=get<int64_t>(stats+0x18);
  if(logical->id==1000018&&hp>0){
   // 553310 at the validated solo tier -> about 331986. The original
   // floor and 2/3-player multipliers remain part of every native recalculation.
   put<float>(stats+0x1854,get<float>(stats+0x1854)*0.60f);
   reinterpret_cast<void(__fastcall*)(uintptr_t)>(base+0x848420)(stats);
   event("uminyudo_hp_scaled",hp,get<int64_t>(stats+0x18),330000);
  }
  if(logical->id==1000017){
   auto ki=get<float>(stats+0x4c);
   put<float>(stats+0x1858,get<float>(stats+0x1858)*1.5f);
   reinterpret_cast<void(__fastcall*)(uintptr_t)>(base+0x848420)(stats);
   put<float>(stats+0x1854,get<float>(stats+0x1854)*0.56f);
   reinterpret_cast<void(__fastcall*)(uintptr_t)>(base+0x848420)(stats);
   eye_register_health(actor,get<int64_t>(stats+0x18),placement);
   event("eye_first_phase_hp_scaled",hp,get<int64_t>(stats+0x18),56);
   event("eye_first_phase_ki_scaled",(int)ki,(int)get<float>(stats+0x4c),150);
  }
  if(endless::double_low_hp(hp)){
   put<float>(stats+0x1854,get<float>(stats+0x1854)*2.0f);
   auto ki=get<float>(stats+0x4c);
   put<float>(stats+0x1858,get<float>(stats+0x1858)*1.5f);
   reinterpret_cast<void(__fastcall*)(uintptr_t)>(base+0x848420)(stats);
   reinterpret_cast<void(__fastcall*)(uintptr_t)>(base+0x7eb360)(stats+0x10);
   reinterpret_cast<void(__fastcall*)(uintptr_t)>(base+0x7eb380)(stats+0x40);
   event("low_hp_doubled",logical->id,hp,get<int64_t>(stats+0x18));
   event("low_hp_ki_scaled",logical->id,(int)ki,(int)get<float>(stats+0x4c));
  }
  // Reductions are relative to the previous release's final stats, including
  // the low-HP enemy boost above, and use logical IDs in every carrier slot.
  float ki_divisor=1.0f;
  if(logical->id>=1000002&&logical->id<=1000012)ki_divisor=1.5f; // All weapon teachers; Kintoki retains his previous reduction.
  else if(logical->id==1000001)ki_divisor=1.3f*1.2f; // Additional Bokuden reduction.
  else if(logical->id==1000018)ki_divisor=1.3f;
  else if(logical->id==1000014||logical->id==1000015){
   ki_divisor=1.3f;
   put<float>(stats+0x1854,get<float>(stats+0x1854)/1.3f);
  }
  if(ki_divisor>1.0f){
   auto ki=get<float>(stats+0x4c);
   put<float>(stats+0x1858,get<float>(stats+0x1858)/ki_divisor);
   reinterpret_cast<void(__fastcall*)(uintptr_t)>(base+0x848420)(stats);
   event("boss_ki_reduced",logical->id,(int)ki,(int)get<float>(stats+0x4c));
  }
  if(logical->id==1000019||logical->id==1000020){
   // Kato already receives the ordinary low-HP doubling. Ninja Hanzo's
   // baseline is 2.5 times theirs; 0.8 preserves the revised teacher tier
   // without erasing native floor / multiplayer HP scaling.
   auto maximum=get<int64_t>(stats+0x18);auto ki=get<float>(stats+0x4c);
   if(maximum>0&&ki>0){
    if(logical->id==1000020)put<float>(stats+0x1854,get<float>(stats+0x1854)*0.8f);
    put<float>(stats+0x1858,get<float>(stats+0x1858)*3000.0f/ki);
    reinterpret_cast<void(__fastcall*)(uintptr_t)>(base+0x848420)(stats);
   }
  }
  if(logical->id==1000013){
   auto before=get<int64_t>(stats+0x18);
   put<float>(stats+0x1854,get<float>(stats+0x1854)*1.3f);
   reinterpret_cast<void(__fastcall*)(uintptr_t)>(base+0x848420)(stats);
   event("kukai_hp_increased",before,get<int64_t>(stats+0x18),130);
  }
  if(dojo_teacher(logical->id)){
   auto before=get<float>(stats+0x4c);
   put<float>(stats+0x1858,get<float>(stats+0x1858)*1.2f);
   reinterpret_cast<void(__fastcall*)(uintptr_t)>(base+0x848420)(stats);
   event("dojo_ki_increased",(int)logical->id,(int)before,(int)get<float>(stats+0x4c));
  }
  dojo_register_recovery(actor,placement,logical->id);
  reinterpret_cast<void(__fastcall*)(uintptr_t)>(base+0x7eb360)(stats+0x10);
  reinterpret_cast<void(__fastcall*)(uintptr_t)>(base+0x7eb380)(stats+0x40);
  event("boss_scaled",logical->id,get<int64_t>(stats+0x18),(int)get<float>(stats+0x4c));
 }
 if(creating_eye)--eye_creation_depth;
 --calls;return actor;
}
