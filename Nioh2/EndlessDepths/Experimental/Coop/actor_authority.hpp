// Match native Otakemaru controller 810cd7..810d04. A Steam host is not
// necessarily the simulation owner of an individual enemy.
static bool coop_simulates_actor(uintptr_t actor){
 if(!actor||stop_requested)return false;
 if(!reinterpret_cast<bool(*)()>(base+0x107aec0)())return true;
 auto state=reinterpret_cast<uintptr_t(*)(uintptr_t)>(base+0x10780a0)(actor);
 return !state||get<int>(state)==0;
}
