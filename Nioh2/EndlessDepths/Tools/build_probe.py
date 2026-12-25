import hashlib,json,os,subprocess
from pathlib import Path
root=Path(__file__).resolve().parents[1]
framework=root.parent/'SirinWeaponBag'
build=root/'Build'
zig=framework/'Tools/python-packages/ziglang/zig.exe'
source=root/'Source/mugen_probe.cpp';output=build/'MugenProbe.dll'
objects=[framework/'Build'/n for n in ('buffer.o','hook.o','trampoline.o','hde-hde64.o')]
env=dict(os.environ,ZIG_GLOBAL_CACHE_DIR=str(framework/'Tools/zig-cache'),ZIG_LOCAL_CACHE_DIR=str(build/'zig-cache'))
subprocess.run([str(zig),'c++','-target','x86_64-windows-gnu','-std=c++17','-O2','-Wall','-Wextra','-DUNICODE','-D_UNICODE','-fno-exceptions','-fno-rtti','-shared',str(source),*map(str,objects),'-o',str(output),'-luser32'],check=True,env=env)
manifest={'dll':output.name,'sha256':hashlib.sha256(output.read_bytes()).hexdigest(),'source_sha256':hashlib.sha256(source.read_bytes()).hexdigest(),'observes_only':True,'gameplay_writes':False}
(build/'probe-manifest.json').write_text(json.dumps(manifest,indent=2))
print(json.dumps(manifest))
