from pathlib import Path
import json
import hashlib
import os
import subprocess

HERE=Path(__file__).resolve().parent
GAME=HERE.parents[2]
ZIG=GAME/'SirinWeaponBag/Tools/python-packages/ziglang/zig.exe'
BUILD=HERE/'Build'
BUILD.mkdir(exist_ok=True)
env=dict(os.environ,ZIG_GLOBAL_CACHE_DIR=str(GAME/'SirinWeaponBag/Tools/zig-cache'),ZIG_LOCAL_CACHE_DIR=str(BUILD/'zig-cache'))
reports=[]
for name in ['protocol_test','party_test','native_party_test','native_groups_test','native_retry_test','rehearsal_test','battle_test','unified_test','hud_counter_test','network_mode_test','room_control_test']:
 exe=BUILD/(name+'.exe')
 subprocess.run([str(ZIG),'c++','-target','x86_64-windows-gnu','-std=c++17','-O2','-Wall','-Wextra',str(HERE/(name+'.cpp')),'-o',str(exe)],check=True,env=env)
 result=subprocess.run([str(exe)],check=True,capture_output=True,text=True)
 reports.append({'test':name,**json.loads(result.stdout)})
report={'tests':reports,'sources':{p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in sorted(HERE.glob('*.hpp'))+sorted(HERE.glob('*_test.cpp'))},'scope':'two/three-player protocol simulation; no live Steam session or game synchronization validated'}
(BUILD/'protocol-tests.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
print(json.dumps(report))
