"""Build only the existing input proxy with the optional Endless Depths worker."""
import hashlib,json,os,subprocess
from pathlib import Path
root=Path(__file__).resolve().parents[1];framework=root.parent/'SirinWeaponBag';build=root/'Build'
source=root/'Source/loader.cpp';output=build/'dinput8-standalone.dll'
env=dict(os.environ,ZIG_GLOBAL_CACHE_DIR=str(framework/'Tools/zig-cache'),ZIG_LOCAL_CACHE_DIR=str(build/'zig-cache'))
subprocess.run([str(framework/'Tools/python-packages/ziglang/zig.exe'),'c++','-target','x86_64-windows-gnu','-std=c++17','-O2','-Wall','-Wextra','-DUNICODE','-D_UNICODE','-fno-exceptions','-fno-rtti','-shared',str(source),'-o',str(output)],check=True,env=env)
manifest={p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in (source,root/'Source/autoload.hpp',output)}
(build/'standalone-loader-manifest.json').write_text(json.dumps(manifest,indent=2));print(json.dumps(manifest))
