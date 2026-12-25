import hashlib,json,os,subprocess
from pathlib import Path
root=Path(__file__).resolve().parents[1];framework=root.parent/'SirinWeaponBag'
zig=framework/'Tools/python-packages/ziglang/zig.exe';source=root/'Source/boss_labels.cpp';output=root/'Build/BossLabels.exe'
env=dict(os.environ,ZIG_GLOBAL_CACHE_DIR=str(framework/'Tools/zig-cache'),ZIG_LOCAL_CACHE_DIR=str(root/'Build/zig-cache'))
subprocess.run([str(zig),'c++','-target','x86_64-windows-gnu','-std=c++17','-O2','-Wall','-Wextra','-municode',str(source),'-o',str(output),'-lgdi32','-luser32','-limm32'],check=True,env=env)
manifest={'sha256':hashlib.sha256(output.read_bytes()).hexdigest(),'source_sha256':hashlib.sha256(source.read_bytes()).hexdigest()}
manifest['extra_headers']={name:hashlib.sha256((root/'Source'/name).read_bytes()).hexdigest() for name in ('boss_label_state.hpp','boss_search_state.hpp','boss_search_window.hpp','nioh_hud_style.hpp')}
(root/'Build/boss-labels-manifest.json').write_text(json.dumps(manifest,indent=2));print(output)
