import argparse,hashlib,json,os,subprocess
from pathlib import Path
root=Path(__file__).resolve().parents[1];framework=root.parent/'SirinWeaponBag';build=root/'Build'
ap=argparse.ArgumentParser();ap.add_argument('--version',type=int,default=55);ap.add_argument('--profile',action='store_true');args=ap.parse_args()
assert 38<=args.version<1000
zig=framework/'Tools/python-packages/ziglang/zig.exe';source=root/'Source/endless_runtime.cpp';output=build/f'EndlessRuntimeV{args.version}.dll'
objects=[framework/'Build'/n for n in ('buffer.o','hook.o','trampoline.o','hde-hde64.o')]
env=dict(os.environ,ZIG_GLOBAL_CACHE_DIR=str(framework/'Tools/zig-cache'),ZIG_LOCAL_CACHE_DIR=str(build/'zig-cache'))
common=[str(zig),'c++','-target','x86_64-windows-gnu','-std=c++17','-O2','-Wall','-Wextra','-DUNICODE','-D_UNICODE','-fno-exceptions','-fno-rtti']
if args.profile:common.append('-DENDLESS_PROFILE')
subprocess.run([*common,'-shared',str(source),*map(str,objects),'-o',str(output),'-luser32','-lbcrypt'],check=True,env=env)
manifest={'dll':output.name,'sha256':hashlib.sha256(output.read_bytes()).hexdigest(),'source_sha256':hashlib.sha256(source.read_bytes()).hexdigest(),'rules_sha256':hashlib.sha256((root/'Source/rules.hpp').read_bytes()).hexdigest(),'props_sha256':hashlib.sha256((root/'Source/arena_props.hpp').read_bytes()).hexdigest(),'experiment':'endless_alpha','floor':134}
manifest['profile']=args.profile
manifest['signatures_sha256']=hashlib.sha256((root/'Source/native_signatures.hpp').read_bytes()).hexdigest()
manifest['entrance_sha256']=hashlib.sha256((root/'Source/entrance.hpp').read_bytes()).hexdigest()
manifest['settings_sha256']=hashlib.sha256((root/'Source/settings.hpp').read_bytes()).hexdigest()
manifest['catalog_sha256']=hashlib.sha256((root/'Source/boss_catalog.hpp').read_bytes()).hexdigest()
manifest['pool_config_sha256']=hashlib.sha256((root/'Source/pool_config.hpp').read_bytes()).hexdigest()
manifest['balance_sha256']=hashlib.sha256((root/'Source/boss_balance.hpp').read_bytes()).hexdigest()
manifest['names_sha256']=hashlib.sha256((root/'Source/boss_names.hpp').read_bytes()).hexdigest()
manifest['label_state_sha256']=hashlib.sha256((root/'Source/boss_label_state.hpp').read_bytes()).hexdigest()
manifest['records_sha256']=hashlib.sha256((root/'Source/run_records.hpp').read_bytes()).hexdigest()
manifest['record_rules_sha256']=hashlib.sha256((root/'Source/run_record_rules.hpp').read_bytes()).hexdigest()
manifest['companion_sha256']=hashlib.sha256((root/'Source/companion.hpp').read_bytes()).hexdigest()
manifest['helpers_sha256']=hashlib.sha256((root/'Source/start_helpers.hpp').read_bytes()).hexdigest()
manifest['eye_sha256']=hashlib.sha256((root/'Source/eye_otakemaru.hpp').read_bytes()).hexdigest()
manifest['uminyudo_sha256']=hashlib.sha256((root/'Source/uminyudo.hpp').read_bytes()).hexdigest()
manifest['session_sha256']=hashlib.sha256((root/'Source/session_resume.hpp').read_bytes()).hexdigest()
manifest['travel_sha256']=hashlib.sha256((root/'Source/fast_travel.hpp').read_bytes()).hexdigest()
manifest['arena_safety_sha256']=hashlib.sha256((root/'Source/arena_safety.hpp').read_bytes()).hexdigest()
manifest['extra_headers']={name:hashlib.sha256((root/'Source'/name).read_bytes()).hexdigest() for name in ('hud_counter_rules.hpp','mode_rules.hpp','infinite_supplies.hpp','boss_search.hpp','boss_search_state.hpp','boss_search_runtime.hpp','settings_exit.hpp','dark_realm.hpp')}
manifest['extra_headers'].update({name:hashlib.sha256((root/'Source'/name).read_bytes()).hexdigest() for name in ('known_hook_compat.hpp','known_hook_chain.hpp')})
(build/'runtime-manifest.json').write_text(json.dumps(manifest,indent=2));print(json.dumps(manifest))
