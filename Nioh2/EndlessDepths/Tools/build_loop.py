import hashlib,json,os,subprocess
from pathlib import Path
root=Path(__file__).resolve().parents[1];framework=root.parent/'SirinWeaponBag';build=root/'Build'
zig=framework/'Tools/python-packages/ziglang/zig.exe';source=root/'Source/mugen_loop.cpp';output=build/'MugenLoop.dll'
objects=[framework/'Build'/n for n in ('buffer.o','hook.o','trampoline.o','hde-hde64.o')]
env=dict(os.environ,ZIG_GLOBAL_CACHE_DIR=str(framework/'Tools/zig-cache'),ZIG_LOCAL_CACHE_DIR=str(build/'zig-cache'))
common=[str(zig),'c++','-target','x86_64-windows-gnu','-std=c++17','-O2','-Wall','-Wextra','-DUNICODE','-D_UNICODE','-fno-exceptions','-fno-rtti']
subprocess.run([*common,str(root/'Source/rules_test.cpp'),'-o',str(build/'rules_test.exe')],check=True,env=env)
subprocess.run([str(build/'rules_test.exe')],check=True)
subprocess.run([*common,'-shared',str(source),*map(str,objects),'-o',str(output),'-luser32'],check=True,env=env)
manifest={'dll':output.name,'sha256':hashlib.sha256(output.read_bytes()).hexdigest(),'source_sha256':hashlib.sha256(source.read_bytes()).hexdigest(),'rules_sha256':hashlib.sha256((root/'Source/rules.hpp').read_bytes()).hexdigest(),'experiment':'four_extra_sets_with_unload','max_extra_sets':4,'floor':134}
(build/'loop-manifest.json').write_text(json.dumps(manifest,indent=2));print(json.dumps(manifest))
