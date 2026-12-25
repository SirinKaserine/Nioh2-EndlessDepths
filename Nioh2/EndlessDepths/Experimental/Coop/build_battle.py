"""Build an isolated battle prototype. Does not replace or install the solo DLL."""
from pathlib import Path
import hashlib
import json
import os
import re
import subprocess

HERE=Path(__file__).resolve().parent
ROOT=HERE.parents[1]
GAME=ROOT.parent
BUILD=HERE/'BattleBuild'
STAGE=BUILD/'Source'
STAGE.mkdir(parents=True,exist_ok=True)

def replace_function(text,signature,body):
    at=text.index(signature)
    begin=text.index('{',at)
    depth=1
    end=begin+1
    while depth:
        if text[end]=='{':depth+=1
        elif text[end]=='}':depth-=1
        end+=1
    return text[:begin+1]+'\n'+body+'\n'+text[end-1:]

for p in (ROOT/'Source').glob('*.hpp'):
    (STAGE/p.name).write_bytes(p.read_bytes())
for name in ['rules.hpp','boss_catalog.hpp']:
    (STAGE/name).write_text('#pragma once\n#include "'+(ROOT/'Source'/name).as_posix()+'"\n',encoding='utf-8')
s=(ROOT/'Source/endless_runtime.cpp').read_text(encoding='utf-8')
s=s.replace('// This manager lives', '#include "battle_status.hpp"\n// This manager lives',1)
s=s.replace('endless-events.ndjson','battle-events.ndjson')
s=s.replace('#include "../../SirinWeaponBag/Tools/minhook-1.3.4/include/MinHook.h"',
            '#include "'+(GAME/'SirinWeaponBag/Tools/minhook-1.3.4/include/MinHook.h').as_posix()+'"')
s=s.replace('static bool valid(uintptr_t m)', 'static bool coop_authority=false;\nstatic void coop_tick();\nstatic bool coop_native_can_update();\nstatic bool valid(uintptr_t m)')
s=s.replace('&&get<int>(o+0x1d40)==0;', ';',1)
s=s.replace('#include "eye_otakemaru.hpp"', '#include "native_battle_bindings.hpp"\n#include "actor_authority.hpp"\nstatic float coop_factor(uintptr_t stats,bool ki){float h=1,k=1;return endless::coop::NativeBattleBindings(base).compensation(stats,h,k)?(ki?k:h):1.f;}\n#include "eye_otakemaru.hpp"')
s=s.replace('#include "rules.hpp"', '#include "rules.hpp"\n#include "battle_rules.hpp"')
s=s.replace('if(!id||id>65535)continue;', 'if(!id||id>65535||!endless::coop::refill_allowed(uint16_t(id)))continue;')
s=s.replace('static bool unload_old(uintptr_t m,bool require_dead=true)', '#include "native_groups.hpp"\nstatic bool unload_old(uintptr_t m,bool require_dead=true)')
s=replace_function(s,'static bool unload_old(uintptr_t m,bool require_dead=true)', '''
 (void)require_dead; // Every existing actor must be dead in both adoption and recycling.
 endless::coop::NativeGroups groups;
 auto read=[](uintptr_t address,void* data,size_t size){SIZE_T got=0;return ReadProcessMemory(GetCurrentProcess(),(void*)address,data,size,&got)&&got==size;};
 if(endless::coop::read_native_groups(m,read,groups)!=endless::coop::GroupRead::Ok||groups.count<3)return false;
 std::array<uint32_t,128> assets{};
 auto data=get<uintptr_t>(base+0x1e19c68),tables=get<uintptr_t>(data+0x38);
 // Validate the entire layout before releasing any resource. In particular,
 // never release an active actor when adopting a vanilla online arena.
 for(unsigned i=0;i<groups.count;++i)for(unsigned j=0;j<groups.groups[i].count;++j){
  auto index=groups.groups[i].first+j;const auto& entry=groups.entries[index];
  if(entry.actor){auto stats=get<uintptr_t>(entry.actor+0x270);
   if(get<uintptr_t>(stats)!=entry.actor||get<int>(stats+0x10)!=1)return false;
  }
  auto row=original_placement_lookup(tables,entry.placement);if(!row)return false;
  assets[index]=reinterpret_cast<uint32_t(*)(uint32_t)>(base+0x971960)(get<uint32_t>(row));if(assets[index]<=100)return false;
 }
 for(unsigned i=0;i<groups.entry_count;++i)reinterpret_cast<void(*)(uint32_t,uint32_t,bool)>(base+0x9887b0)(assets[i],assets[i],false);
 event("coop_old_groups_released",groups.count,groups.entry_count);return true;
''')
s=replace_function(s,'static bool choose(uintptr_t m)', '(void)m;return false; // Selection is owned by BattleSession.')
s=replace_function(s,'static void lifecycle_tick()', 'coop_tick();lightning_tick();if(stop_requested){restore_boss_name();restore(owner()+0x3470);stop_done=true;}')
s=s.replace('static void observe(uintptr_t m)', '#include "native_battle_adapter.hpp"\nstatic void observe(uintptr_t m)')
s=replace_function(s,'static void __fastcall reserve(uintptr_t m)', '++calls;original_reserve(m);--calls;')
s=replace_function(s,'static void __fastcall reset(uintptr_t m)', '++calls;original_reset(m);--calls;')
s=replace_function(s,'static void __fastcall update(uintptr_t m,float dt)', '''++calls;
 coop_tick();lightning_tick();
 if(stop_requested){restore(m);stop_done=true;original(m,dt);--calls;return;}
 if(!valid(m)){original(m,dt);--calls;return;}
 if(coop_native_can_update())original(m,dt);
 eye_sync_health();eye_combat_tick(dt);eye_realm_tick();
 boss_name_tick();--calls;''')
s=replace_function(s,'static void poll_outside_floor()', '// No native calls or shared state changes on the background worker.')
s=s.replace('if(!owner()||get<int>(owner()+0x1d40)!=0){event("requires_offline_game");return 0;}', 'if(!owner())return 0;')
s=s.replace('max_sets=GetPrivateProfileIntW(L"Mode",L"MaxExtraSets",0,path);supplies=GetPrivateProfileIntW(L"Mode",L"RefillJutsu",1,path)!=0;block_loot=GetPrivateProfileIntW(L"Mode",L"BlockLoot",1,path)!=0;', 'max_sets=0;supplies=true;block_loot=true;pool=endless::preset(0);')
s=s.replace('revenge_enabled=GetPrivateProfileIntW(L"Mode",L"Revenge",0,path)!=0;', 'revenge_enabled=false;')
s=s.replace('if(!load_pool_settings()){event("invalid_saved_pool");return 0;}', '')
begin=s.index(' wchar_t resume_name[120];')
end=s.index(' HMODULE pinned;',begin)
s=s[:begin]+''' wchar_t executable[32768]{},dllfile[32768]{};
 GetModuleFileNameW(nullptr,executable,32768);GetModuleFileNameW(module,dllfile,32768);
 if(!endless::coop::fingerprint(std::filesystem::path(executable).parent_path(),std::filesystem::path(dllfile),coop_digest,nullptr,false)){event("coop_fingerprint_failed");return 0;}
 coop_transport_ready=coop_transport.initialize();if(!coop_transport_ready){event("coop_steam_unavailable");return 0;}
 coop_account_init(coop_transport.self);
'''+s[end:]
# Retain only relevant hooks; no solo entrance, settings, companion, recording,
# auto-travel or automatic pool editing is installed in the battle prototype.
remove=['entry_init','entry_format','entry_start','upgrade_open','script_menu_open','follow_voice','pick_npc','reserve_npc','create_npc','interaction_player','companion_voice','motion_speed','dojo_ki_update','recalculate_stats']
for name in remove:
    s=re.sub(r'MH_CreateHook\(\(void\*\)\(base\+0x[0-9a-f]+\),\(void\*\)&'+name+r',\(void\*\*\)&original_'+name+r'\)!=MH_OK\|\|','',s)
s=s.replace('video_init();start_overlays();event("endless_runtime_active",max_sets,pool.size(),10);','start_overlay(L"CoopDisplay.exe");coop_public_stage=2;coop_write_status();event("coop_battle_test_loaded",pool.size(),6,0);')
s=s.replace('while(WaitForSingleObject(stop,50)==WAIT_TIMEOUT){poll_outside_floor();}', 'while(WaitForSingleObject(stop,500)==WAIT_TIMEOUT){coop_write_status();}')
s=s.replace('stop_requested=true;if(!valid(owner()+0x3470))stop_done=true;', 'stop_requested=true;if(!valid(owner()+0x3470))stop_done=true;')
s=s.replace('BOOL WINAPI DllMain', '''static DWORD WINAPI coop_guarded_worker(void* argument){
 auto result=worker(argument);coop_public_stage=coop_public_stage.load()==2?3:-1;coop_write_status();return result;
}
BOOL WINAPI DllMain''')
s=s.replace('CreateThread(nullptr,0,worker,nullptr,0,nullptr)', 'CreateThread(nullptr,0,coop_guarded_worker,nullptr,0,nullptr)')
s=s.replace('video_close();close_boss_names();','coop_close_display();close_boss_names();')
s=s.replace('if(!native_signatures_match())return 0;', '''if(!native_signatures_match())return 0;
 {const unsigned char expected[]={0x0f,0xb6,0x81,0xc2,0x07,0,0,0xc3};if(memcmp((void*)(base+0x97f250),expected,sizeof expected))return 0;}
 {const unsigned char expected[]={0x48,0x8b,0xc4,0x57,0x41,0x54,0x41,0x55};if(memcmp((void*)(base+0x9ae1a0),expected,sizeof expected))return 0;}
 {const unsigned char expected[]={0x48,0x89,0x5c,0x24,0x08,0x48,0x89,0x74,0x24,0x10};if(memcmp((void*)(base+0x974ca0),expected,sizeof expected))return 0;}
 {const unsigned char expected[]={0xe8,0xfd,0xa4,0xfe,0xff,0x48,0x85,0xc0};if(memcmp((void*)(base+0x98a79e),expected,sizeof expected))return 0;}
 {const unsigned char expected[]={0x48,0x83,0xec,0x28,0xe8,0x07,0xba,0x0a};if(memcmp((void*)(base+0x982800),expected,sizeof expected))return 0;}
 {const unsigned char expected[]={0x40,0x55,0x57,0x41,0x56,0x48,0x83,0xec,0x40};if(memcmp((void*)(base+0x9a2920),expected,sizeof expected))return 0;}
 {const unsigned char expected[]={0x4c,0x8b,0xdc,0x55,0x57,0x41,0x56,0x49,0x8d,0xab,0xe8,0xfe,0xff,0xff};if(memcmp((void*)(base+0xe60aa0),expected,sizeof expected)){event("coop_lobby_signature_rejected");return 0;}}
 {const unsigned char expected[]={0x48,0x83,0xec,0x28,0x48,0x85,0xc9,0x0f,0x84,0x92,0,0,0};if(memcmp((void*)(base+0x10780a0),expected,sizeof expected)){event("coop_actor_owner_signature_rejected");return 0;}}
''')
s=s.replace('MH_EnableHook(MH_ALL_HOOKS)!=MH_OK','MH_CreateHook((void*)(base+0xe60aa0),(void*)&coop_lobby_tick,(void**)&coop_original_lobby_tick)!=MH_OK||MH_EnableHook(MH_ALL_HOOKS)!=MH_OK')
s=s.replace('MH_EnableHook(MH_ALL_HOOKS)!=MH_OK', 'MH_CreateHook((void*)(base+0x97f250),(void*)&coop_all_dead,(void**)&coop_original_all_dead)!=MH_OK||MH_CreateHook((void*)(base+0x9ae1a0),(void*)&coop_tokoyo_tick,(void**)&coop_original_tokoyo_tick)!=MH_OK||MH_CreateHook((void*)(base+0x974ca0),(void*)&coop_extra_group_row,(void**)&coop_original_extra_group_row)!=MH_OK||MH_CreateHook((void*)(base+0x982800),(void*)&coop_retry_allowed,(void**)&coop_original_retry_allowed)!=MH_OK||MH_CreateHook((void*)(base+0x9a2920),(void*)&coop_native_retry,(void**)&coop_original_native_retry)!=MH_OK||MH_EnableHook(MH_ALL_HOOKS)!=MH_OK')
(STAGE/'endless_runtime.cpp').write_text(s,encoding='utf-8')

p=STAGE/'session_resume.hpp';s=p.read_text(encoding='utf-8');s=replace_function(s,'static void session_resume()', '// Online activation requires this session\'s full handshake.');p.write_text(s,encoding='utf-8')
p=STAGE/'settings.hpp';s=p.read_text(encoding='utf-8');s=s.replace('if(id==209738){id=528149;event("settings_npc_suzuka",209738,id);}\n  else id=', 'id=');p.write_text(s,encoding='utf-8')
p=STAGE/'fast_travel.hpp';s=p.read_text(encoding='utf-8')
s=s.replace('++calls;auto previous=requested_travel_item;', '''++calls;
 auto o=owner();bool prep=get<int>(o+0x21b8)==1||(get<int>(o+0x21b8)==3&&get<uint8_t>(o+0x33e3)==0);
 if(endless::coop::return_item_blocked(item,valid(o+0x3470)&&!stop_requested,prep)){event("coop_return_item_blocked",item);--calls;return false;}
 auto previous=requested_travel_item;''')
# Retain the original online confirmation and consumption when exit is allowed.
s=replace_function(s,'static bool fast_travel_allowed()', 'return false; // Native online confirmation must remain intact.')
p.write_text(s,encoding='utf-8')
p=STAGE/'boss_balance.hpp';s=p.read_text(encoding='utf-8')
s=s.replace('endless::double_low_hp(hp)', 'endless::double_low_hp(int64_t(hp/coop_factor(stats,false)))').replace('*3000.0f/ki', '*3000.0f*coop_factor(stats,true)/ki')
# The opening form cannot depend on each endpoint's different guardian.
s=replace_function(s,'static int eye_opening_motion()', 'return 177; // Common opening; subsequent forms belong to the native actor owner.')
s=s.replace('event("boss_scaled",logical->id,get<int64_t>(stats+0x18),(int)get<float>(stats+0x4c));', '''event("boss_scaled",logical->id,get<int64_t>(stats+0x18),(int)get<float>(stats+0x4c));
  event("coop_native_scaling",logical->id,get<uint8_t>(stats+0x1839),get<uint8_t>(stats+0x183b));
  event("coop_native_factors",logical->id,int(coop_factor(stats,false)*1000),int(coop_factor(stats,true)*1000));''')
p.write_text(s,encoding='utf-8')

# Native AI/motion dispatch can be authoritative on a guest. Both endpoints
# retain the same phase policy; only the current native owner rotates forms.
# No global host-only guard is injected into AIValue/BeginMotion.
# Recalculation itself is now wholly native; preserve the callable original.
p=STAGE/'endless_runtime.cpp';s=p.read_text(encoding='utf-8')
s=s.replace('if(!native_signatures_match())return 0;', 'if(!native_signatures_match())return 0;original_recalculate_stats=reinterpret_cast<RecalculateStats>(base+0x848420);')
p.write_text(s,encoding='utf-8')

# Fail a build if future solo source edits silently bypass a co-op policy.
assert 'endless::coop::refill_allowed(uint16_t(id))' in s
assert '&dojo_ki_update,(void**)&original_dojo_ki_update' not in s
assert '&recalculate_stats,(void**)&original_recalculate_stats' not in s
assert 'eye_sync_health();eye_combat_tick(dt);' in s
assert 'return false; // Native online confirmation must remain intact.' in (STAGE/'fast_travel.hpp').read_text(encoding='utf-8')

zig=GAME/'SirinWeaponBag/Tools/python-packages/ziglang/zig.exe'
objects=[GAME/'SirinWeaponBag/Build'/n for n in ['buffer.o','hook.o','trampoline.o','hde-hde64.o']]
env=dict(os.environ,ZIG_GLOBAL_CACHE_DIR=str(GAME/'SirinWeaponBag/Tools/zig-cache'),ZIG_LOCAL_CACHE_DIR=str(BUILD/'zig-cache'))
out=BUILD/'EndlessCoopBattleV06.dll'
subprocess.run([str(zig),'c++','-target','x86_64-windows-gnu','-std=c++17','-DENDLESS_COOP_BATTLE','-O2','-Wall','-Wextra','-Wno-unused-function','-Wno-unused-variable','-fno-exceptions','-fno-rtti','-I',str(HERE),'-shared',str(STAGE/'endless_runtime.cpp'),*map(str,objects),'-o',str(out),'-luser32','-lbcrypt'],check=True,env=env)
report={'dll':out.name,'sha256':hashlib.sha256(out.read_bytes()).hexdigest(),'installed':False,'release_ready':False,'pending':['native party retry live validation','live load/spawn validation','co-op entrance UI','2/3-player live scaling validation'],'sources':{p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in [HERE/'battle_session.hpp',HERE/'native_battle_adapter.hpp',HERE/'native_battle_bindings.hpp',HERE/'native_groups.hpp',HERE/'native_retry.hpp',STAGE/'endless_runtime.cpp']}}
(BUILD/'battle-build.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
manifest={'schema':1,'version':'0.6','experiment':'coop-battle-test','gameplay_enabled':True,'dll':out.name,'sha256':report['sha256'],'game_sha256':'d8aedf1a5ba4d5bd5dc5cb84904c60988ad1574c06ed214d254fd0c673aa39a7','sources':{p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in sorted(HERE.glob('*.hpp'))+sorted(HERE.glob('*.cpp'))},'stage_sources':{p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in sorted(STAGE.glob('*')) if p.is_file()}}
display=BUILD/'CoopDisplay.exe'
subprocess.run([str(zig),'c++','-target','x86_64-windows-gnu','-std=c++17','-O2','-Wall','-Wextra','-municode',str(HERE/'battle_display.cpp'),'-o',str(display),'-lgdi32','-luser32'],check=True,env=env)
manifest['helpers']={display.name:hashlib.sha256(display.read_bytes()).hexdigest()}
(BUILD/'battle-manifest.json').write_text(json.dumps(manifest,indent=2)+'\n',encoding='utf-8')
print(json.dumps(report))
