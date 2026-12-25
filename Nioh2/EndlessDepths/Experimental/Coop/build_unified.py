"""Build one dispatching runtime; never installs it or starts the game."""
from pathlib import Path
import hashlib
import json
import os
import re
import subprocess

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
GAME = ROOT.parent
BUILD = HERE / 'UnifiedBuild'
STAGE = BUILD / 'Source'
STAGE.mkdir(parents=True, exist_ok=True)


def inject(text, signature, body):
    start = text.index('{', text.index(signature)) + 1
    return text[:start] + '\n' + body + '\n' + text[start:]


def replace_once(text, old, new):
    assert text.count(old) == 1, (old, text.count(old))
    return text.replace(old, new, 1)


for path in (ROOT / 'Source').glob('*.hpp'):
    if path.name.startswith('video_'):continue
    (STAGE / path.name).write_bytes(path.read_bytes())
for name in ('rules.hpp', 'boss_catalog.hpp'):
    (STAGE / name).write_text('#pragma once\n#include "' + (ROOT/'Source'/name).as_posix() + '"\n', encoding='utf-8')

s = (ROOT/'Source/endless_runtime.cpp').read_text(encoding='utf-8')
s = s.replace('#include "../../SirinWeaponBag/Tools/minhook-1.3.4/include/MinHook.h"',
              '#include "' + (GAME/'SirinWeaponBag/Tools/minhook-1.3.4/include/MinHook.h').as_posix() + '"')
start = s.index('static void event(')
end = s.index('// This manager lives', start)
s = s[:start] + '''#include "async_log.hpp"
static void event(const char* name,int64_t a=0,int64_t b=0,int64_t c=0){
 char line[1024];snprintf(line,sizeof line,"{\\"tick\\":%llu,\\"event\\":\\"%s\\",\\"a\\":%lld,\\"b\\":%lld,\\"c\\":%lld}\\n",(unsigned long long)GetTickCount64(),name,(long long)a,(long long)b,(long long)c);runtime_log_line(line);
}
#include "battle_status.hpp"
''' + s[end:]
s = s.replace('static std::atomic<bool> entry_active{false};', '''static std::atomic<bool> entry_active{false};
#include "network_mode.hpp"
static std::atomic<bool> coop_verified_guest_lobby{false};
static bool coop_read_native(uintptr_t p,void* v,size_t size){SIZE_T n=0;return ReadProcessMemory(GetCurrentProcess(),(void*)p,v,size,&n)&&n==size;}
static bool coop_raw_online(){return endless::coop::network_context(base,owner(),coop_read_native,coop_verified_guest_lobby.load(std::memory_order_relaxed));}
static bool coop_has_authorized_visit(){return entry_active&&coop_public_ready&&!coop_public_halted;}
static endless::coop::DepartureHandoff coop_departure;
// Within a synchronous native callback the network context is shared by the
// nested stat, effect and menu checks. A new callback samples it again.
static thread_local int coop_read_scope=-1;
struct CoopReadScope {
 int prior=coop_read_scope;
 CoopReadScope(){if(prior<0)coop_read_scope=coop_raw_online()?1:0;}
 ~CoopReadScope(){coop_read_scope=prior;}
};
static bool coop_online(){return framework_enabled&&(coop_has_authorized_visit()||(coop_read_scope<0?coop_raw_online():coop_read_scope!=0));}
static bool coop_authority=false;
static void coop_tick();static bool coop_native_can_update();static void unified_mode_tick(bool online);
''')
s = replace_once(s, 'return entry_active&&session_mode==endless::SessionMode::Infinite;',
                  'return entry_active&&(coop_online()?bool(coop_public_ready):session_mode==endless::SessionMode::Infinite);')
s = replace_once(s, 'return entry_active&&session_mode==endless::SessionMode::Expedition;',
                  'return entry_active&&!coop_online()&&session_mode==endless::SessionMode::Expedition;')
s = replace_once(s, 'endless::native_floor_valid(session_mode,get<int>(o+0x21b4))&&get<int>(o+0x1d40)==0;',
                  '(coop_online()?endless::coop::network_depth_enabled(entry_active,coop_public_ready,get<int>(o+0x21b4)):endless::native_floor_valid(session_mode,get<int>(o+0x21b4)));')
s = s.replace('#include "eye_otakemaru.hpp"', '''#include "native_battle_bindings.hpp"
#include "actor_authority.hpp"
static float coop_factor(uintptr_t stats,bool ki){if(!coop_online())return 1.f;float h=1,k=1;return endless::coop::NativeBattleBindings(base).compensation(stats,h,k)?(ki?k:h):1.f;}
#include "eye_otakemaru.hpp"''')
s = s.replace('infinite_mode()&&block_loot', 'infinite_mode()&&(coop_online()||block_loot)')
s = replace_once(s, 'if(!supplies)return;', 'if(!supplies&&!coop_online())return;')
s = replace_once(s, 'if(!id||id>65535)continue;', 'if(!id||id>65535||(coop_online()&&!endless::coop::refill_allowed(uint16_t(id))))continue;')
s = inject(s, 'static void lifecycle_tick()', '''coop_tick();CoopReadScope read_scope;
 if(coop_online()){lightning_tick();if(stop_requested){restore_boss_name();restore(owner()+0x3470);stop_done=true;}return;}''')
# Share the proven native model recycling implementation without executing the
# temporary builder. Keep the original solo function for preparation pool edits.
prior = (HERE/'BattleBuild/Source/endless_runtime.cpp').read_text(encoding='utf-8')
a = prior.index('static bool unload_old(uintptr_t m,bool require_dead=true)')
b = prior.index('{', a) + 1
depth = 1
while depth:
    if prior[b] == '{': depth += 1
    elif prior[b] == '}': depth -= 1
    b += 1
coop_unload = prior[a:b].replace('static bool unload_old(', 'static bool coop_unload_old(')
s = s.replace('static bool unload_old(uintptr_t m,bool require_dead=true)', '#include "native_groups.hpp"\n' + coop_unload + '\nstatic bool unload_old(uintptr_t m,bool require_dead=true)')
s = inject(s, 'static bool unload_old(uintptr_t m,bool require_dead=true)', 'if(coop_online())return coop_unload_old(m,require_dead);')
s = inject(s, 'static bool choose(uintptr_t m)', 'if(coop_online()){event("coop_solo_pool_blocked");return false;}')
s = s.replace('static void observe(uintptr_t m)', '#include "native_battle_adapter.hpp"\n#include "unified_hooks.hpp"\nstatic void observe(uintptr_t m)')
s = inject(s, 'static void __fastcall reserve(uintptr_t m)', 'if(coop_online()){++calls;original_reserve(m);--calls;return;}')
s = inject(s, 'static void __fastcall reset(uintptr_t m)', 'if(coop_online()){++calls;original_reset(m);--calls;return;}')
s = inject(s, 'static void __fastcall update(uintptr_t m,float dt)', '''coop_tick();CoopReadScope read_scope;
 if(!stop_requested&&coop_departure.waiting&&valid(m))return;
 if(coop_online()){
  ++calls;lightning_tick();
  if(stop_requested){restore(m);stop_done=true;original(m,dt);--calls;return;}
  if(!valid(m)){original(m,dt);--calls;return;}
  if(coop_native_can_update())original(m,dt);
  eye_sync_health();eye_combat_tick(dt);eye_realm_tick();boss_name_tick();--calls;return;
 }''')
s = inject(s, 'static void poll_outside_floor()', 'if(coop_online())return;')
s = replace_once(s, 'if(!owner()||get<int>(owner()+0x1d40)!=0){event("requires_offline_game");return 0;}', 'if(!owner())return 0;')
s = replace_once(s, 'if(!native_signatures_match())return 0;', '''if(!native_signatures_match()||!unified_coop_signatures())return 0;
 wchar_t executable[32768]{},dllfile[32768]{};
 GetModuleFileNameW(nullptr,executable,32768);GetModuleFileNameW(module,dllfile,32768);
 if(!endless::coop::fingerprint(std::filesystem::path(executable).parent_path(),std::filesystem::path(dllfile),coop_digest,nullptr,false)){event("coop_fingerprint_failed");return 0;}
 coop_transport_ready=coop_transport.initialize();
 if(coop_transport_ready)coop_account_init(coop_transport.self);else event("coop_steam_unavailable_solo_retained");''')
s = replace_once(s, 'MH_CreateHook((void*)(base+0x848420),(void*)&recalculate_stats,(void**)&original_recalculate_stats)!=MH_OK||', '')
s = replace_once(s, 'if(!native_signatures_match()||!unified_coop_signatures())return 0;', 'if(!native_signatures_match()||!unified_coop_signatures())return 0;original_recalculate_stats=reinterpret_cast<RecalculateStats>(base+0x848420);')
extra_hooks = [('e4b0a0','coop_mission_labels'),('c94e50','coop_number_open'),('10f2390','coop_layout_text'),('e60aa0','coop_lobby_tick'),('97f250','coop_all_dead'),('9ae1a0','coop_tokoyo_tick'),('974ca0','coop_extra_group_row'),('982800','coop_retry_allowed'),('9a2920','coop_native_retry')]
hook_text = ''.join('MH_CreateHook((void*)(base+0x'+rva+'),(void*)&'+fn+',(void**)&'+fn.replace('coop_', 'coop_original_', 1)+')!=MH_OK||' for rva, fn in extra_hooks)
# The retry function names predate the common prefix convention.
hook_text = hook_text.replace('coop_original_native_retry','coop_original_native_retry')
s = replace_once(s, 'MH_EnableHook(MH_ALL_HOOKS)!=MH_OK', hook_text+'MH_EnableHook(MH_ALL_HOOKS)!=MH_OK')
s = replace_once(s, 'start_overlays();', 'start_overlays();if(coop_transport_ready)start_overlay(L"CoopDisplay.exe");coop_public_stage=2;')
s = replace_once(s, 'while(WaitForSingleObject(stop,50)==WAIT_TIMEOUT){poll_outside_floor();}', '''
 wchar_t diagnostic_name[128];swprintf(diagnostic_name,128,L"Local\\\\EndlessDepths.Diagnostics.%lu",GetCurrentProcessId());
 auto diagnostic_event=CreateEventW(nullptr,TRUE,FALSE,diagnostic_name);uint64_t status_at=0,diagnostic_lease_at=0;
 wchar_t diagnostic_lock_name[128];swprintf(diagnostic_lock_name,128,L"Local\\\\EndlessDepths.DiagnosticTool.%lu",GetCurrentProcessId());
 while(WaitForSingleObject(stop,100)==WAIT_TIMEOUT){
  coop_diagnostics=diagnostic_event&&WaitForSingleObject(diagnostic_event,0)==WAIT_OBJECT_0;
  poll_outside_floor();runtime_log_flush();auto now=GetTickCount64();
  if(coop_diagnostics&&now-diagnostic_lease_at>=1000){
   diagnostic_lease_at=now;auto lease=OpenMutexW(SYNCHRONIZE,FALSE,diagnostic_lock_name);
   if(lease)CloseHandle(lease);else {coop_diagnostics=false;ResetEvent(diagnostic_event);}
  }
  if(now-status_at>=500){status_at=now;coop_write_status();}
 }
 if(diagnostic_event)CloseHandle(diagnostic_event);''')
s = replace_once(s, 'close_boss_names();event("stopped");fclose(log_file);', 'coop_close_display();close_boss_names();coop_public_stage=3;coop_write_status();event("stopped");runtime_log_flush();fclose(log_file);')
s = s.replace('endless-events.ndjson', 'unified-events.ndjson')
s = replace_once(s, 'rng.seed(static_cast<uint32_t>(GetTickCount64()));', '''rng.seed(static_cast<uint32_t>(GetTickCount64()));
 struct FlushWorkerLog {~FlushWorkerLog(){if(log_file){runtime_log_flush();fclose(log_file);log_file=nullptr;}}} flush_worker_log;''')
s = replace_once(s, 'event("stopped");runtime_log_flush();fclose(log_file);', 'event("stopped");runtime_log_flush();if(log_file){fclose(log_file);log_file=nullptr;}')
(STAGE/'endless_runtime.cpp').write_text(s, encoding='utf-8')

def change(name, edits):
    path=STAGE/name
    value=path.read_text(encoding='utf-8')
    for fn in edits:value=fn(value)
    path.write_text(value,encoding='utf-8')

change('entrance.hpp', [lambda t: inject(t,'static bool entrance_available()', 'if(coop_online())return false;'),
 lambda t: inject(t,'static uintptr_t __fastcall entry_start(', '''if(coop||coop_online()){
 // Never forward the solo synthetic 139/144 floors into a native online room.
 if(endless::selected_mode(floor)!=endless::SessionMode::Native){event("coop_solo_entry_rejected",floor);return 0;}
 return original_entry_start(menu,cups,floor,coop);
}''')])
change('settings.hpp', [lambda t: t.replace('if(id==209738)', 'if(id==209738&&!coop_online())'),
                       lambda t: t.replace('return valid(owner()+0x3470)&&!stop_requested', 'return !coop_online()&&valid(owner()+0x3470)&&!stop_requested')])
# Native offline dialogues / companion creation must not run in an expedition.
for name, signature, body in [
 ('companion.hpp','static void companion_tick()', 'if(coop_online())return;'),
 ('companion.hpp','static void __fastcall reserve_npc(', 'if(coop_online()){original_reserve_npc(m);return;}'),
 ('companion.hpp','static void __fastcall create_npc(', 'if(coop_online()){original_create_npc(m);return;}'),
 ('companion.hpp','static uint16_t __fastcall interaction_player(', 'if(coop_online())return original_interaction_player(vm);'),
 ('companion.hpp','static uint16_t __fastcall companion_voice(', 'if(coop_online())return original_companion_voice(vm);'),
 ('settings.hpp','static uint16_t __fastcall follow_voice(', 'if(coop_online())return original_follow_voice(vm);'),
 ('settings.hpp','static uint16_t __fastcall script_menu_open(', 'if(coop_online())return original_script_menu_open(vm);'),
 ('settings.hpp','static void settings_tick()', 'if(coop_online())return;'),
 ('fast_travel.hpp','static bool fast_travel_allowed()', 'if(coop_online())return false;'),
 ('run_records.hpp','static void record_tick(', 'if(coop_online())return;'),
 ('session_resume.hpp','static void session_resume()', 'if(coop_online())return;'),
]:change(name,[lambda t,signature=signature,body=body:inject(t,signature,body)])
# Ki updates also run for every player and ordinary enemy. Query network mode
# only after matching a registered teacher, not once per unrelated Ki update.
# Keep a live mode check on that match: stale solo registration must never
# impose the solo recovery cap on an expedition actor.
change('dark_realm.hpp', [lambda t: replace_once(t,
 'if(valid(owner()+0x3470)&&get<int>(owner()+0x21b8)==3&&',
 'if(!coop_online()&&valid(owner()+0x3470)&&get<int>(owner()+0x21b8)==3&&')])
change('fast_travel.hpp',[lambda t: inject(t,'static bool __fastcall return_request(', '''if(coop_online()){
 auto o=owner();bool preparation=get<int>(o+0x21b8)==1||(get<int>(o+0x21b8)==3&&get<uint8_t>(o+0x33e3)==0);
 if(endless::coop::return_item_blocked(item,valid(o+0x3470)&&!stop_requested,preparation,coop_public_halted)){event("coop_return_item_blocked",item);return false;}
 return original_return_request(motion,item,slot,count,flag);
}''')])
change('boss_balance.hpp', [lambda t:t.replace('endless::double_low_hp(hp)', 'endless::double_low_hp(int64_t(hp/coop_factor(stats,false)))').replace('*3000.0f/ki', '*3000.0f*coop_factor(stats,true)/ki')])
change('uminyudo.hpp',[lambda t:t.replace('reinterpret_cast<void(__fastcall*)(uintptr_t)>(base+0x7f8d20)(st+0x40);', '''// Replicas must not reset Ki received through native network replication.
   if(!coop_online()||coop_simulates_actor(actor))reinterpret_cast<void(__fastcall*)(uintptr_t)>(base+0x7f8d20)(st+0x40);''')])
# The development snapshots remain in their own folder; the installed V63 is untouched.
zig=GAME/'SirinWeaponBag/Tools/python-packages/ziglang/zig.exe'
objects=[GAME/'SirinWeaponBag/Build'/name for name in ('buffer.o','hook.o','trampoline.o','hde-hde64.o')]
env=dict(os.environ,ZIG_GLOBAL_CACHE_DIR=str(GAME/'SirinWeaponBag/Tools/zig-cache'),ZIG_LOCAL_CACHE_DIR=str(BUILD/'zig-cache'))
out=BUILD/'EndlessRuntime.dll'
subprocess.run([str(zig),'c++','-target','x86_64-windows-gnu','-std=c++17','-DENDLESS_COOP_BATTLE','-DENDLESS_UNIFIED','-O2','-Wall','-Wextra','-Wno-unused-function','-Wno-unused-variable','-fno-exceptions','-fno-rtti','-I',str(HERE),'-shared',str(STAGE/'endless_runtime.cpp'),*map(str,objects),'-o',str(out),'-luser32','-lbcrypt'],check=True,env=env)
display=BUILD/'CoopDisplay.exe'
subprocess.run([str(zig),'c++','-target','x86_64-windows-gnu','-std=c++17','-O2','-Wall','-Wextra','-municode',str(HERE/'battle_display.cpp'),'-o',str(display),'-lgdi32','-luser32'],check=True,env=env)
labels=BUILD/'BossLabels.exe'
subprocess.run([str(zig),'c++','-target','x86_64-windows-gnu','-std=c++17','-O2','-Wall','-Wextra','-municode',str(ROOT/'Source/boss_labels.cpp'),'-o',str(labels),'-lgdi32','-luser32','-limm32'],check=True,env=env)

digest=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
manifest={'schema':1,'menu_api':1,'version':'0.8.0','release_version':'1.2.0-preview.1','experiment':'unified-battle-test','gameplay_enabled':True,'dll':out.name,'sha256':digest(out),'game_sha256':'d8aedf1a5ba4d5bd5dc5cb84904c60988ad1574c06ed214d254fd0c673aa39a7','sources':{p.name:digest(p) for p in sorted(HERE.glob('*.hpp'))+sorted(HERE.glob('*.cpp'))},'stage_sources':{p.name:digest(p) for p in sorted(STAGE.glob('*')) if p.is_file()},'helpers':{display.name:digest(display),labels.name:digest(labels)},'builder_sha256':digest(Path(__file__)), 'native_recycler_source_sha256':digest(HERE/'BattleBuild/Source/endless_runtime.cpp'), 'live_tested':False}
manifest['presentation_sources']={n:digest(ROOT/'Source'/n) for n in ('boss_labels.cpp','nioh_hud_style.hpp','boss_search_window.hpp','boss_label_state.hpp','boss_search_state.hpp','overlay_poll.hpp','framework_counters.hpp')}
(BUILD/'unified-manifest.json').write_text(json.dumps(manifest,indent=2)+'\n',encoding='utf-8')
print(json.dumps({'built':str(out),'sha256':manifest['sha256'],'installed':False,'game_started':False}))
