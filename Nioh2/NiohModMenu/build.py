from pathlib import Path
import os,subprocess
d=Path(__file__).resolve().parent;game=d.parent
zig=game/'SirinWeaponBag/Tools/python-packages/ziglang/zig.exe';img=d/'ThirdParty/imgui'
env=dict(os.environ,ZIG_GLOBAL_CACHE_DIR=str(game/'SirinWeaponBag/Tools/zig-cache'),ZIG_LOCAL_CACHE_DIR=str(d/'Build/zig-cache'))
# Bake only the characters used by the framework itself. Manifest glyphs are
# added when the settings page opens, without constructing a full CJK atlas.
chars=sorted({c for p in (d/'Source').glob('*.hpp') for c in p.read_text('utf-8') if ord(c)>=0x3000})
(d/'Source/ui_characters.inc').write_text('u8"'+''.join(chars)+'"\n',encoding='utf-8')
src=[d/'Source/framework.cpp',*[img/x for x in ['imgui.cpp','imgui_draw.cpp','imgui_tables.cpp','imgui_widgets.cpp','backends/imgui_impl_dx11.cpp']]]
subprocess.run([str(zig),'c++','-target','x86_64-windows-gnu','-std=c++17','-O2','-DNDEBUG','-DIMGUI_DISABLE_DEBUG_TOOLS','-I',str(img),'-shared',*map(str,src),*[str(game/'SirinWeaponBag/Build'/(n+'.o')) for n in ('buffer','hook','trampoline','hde-hde64')],'-o',str(d/'Build/NiohModMenu.asi'),'-lbcrypt','-ld3dcompiler_47','-ldxgi','-ld3d11','-ldxguid','-lxinput1_4','-lcomctl32','-limm32','-luser32','-lgdi32','-s'],env=env,check=True)
