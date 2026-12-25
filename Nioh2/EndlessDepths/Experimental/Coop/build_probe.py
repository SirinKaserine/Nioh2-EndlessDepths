from pathlib import Path
import hashlib
import json
import os
import subprocess

HERE=Path(__file__).resolve().parent
GAME=HERE.parents[2]
BUILD=HERE/'Build'
BUILD.mkdir(exist_ok=True)
ZIG=GAME/'SirinWeaponBag/Tools/python-packages/ziglang/zig.exe'
env=dict(os.environ,ZIG_GLOBAL_CACHE_DIR=str(GAME/'SirinWeaponBag/Tools/zig-cache'),ZIG_LOCAL_CACHE_DIR=str(BUILD/'zig-cache'))
out=BUILD/'CoopProbeV8.dll'
subprocess.run([str(ZIG),'c++','-target','x86_64-windows-gnu','-std=c++17','-O2','-Wall','-Wextra','-fno-exceptions','-fno-rtti','-shared',str(HERE/'probe.cpp'),'-o',str(out),'-lbcrypt'],check=True,env=env)
manifest={'schema':1,'experiment':'coop-probe-only','gameplay_enabled':False,'dll':out.name,'sha256':hashlib.sha256(out.read_bytes()).hexdigest(),'sources':{p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in sorted(HERE.glob('*.hpp'))+sorted(HERE.glob('*.cpp'))}}
(BUILD/'probe-manifest.json').write_text(json.dumps(manifest,indent=2)+'\n',encoding='utf-8')
print(json.dumps(manifest))
