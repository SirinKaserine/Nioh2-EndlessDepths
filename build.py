"""Build a separate local copy. Does not need Nioh 2, Steam or an installed mod."""
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import sys

base = Path(__file__).resolve().parent
p = argparse.ArgumentParser(description=__doc__)
p.add_argument('--zig', default=os.getenv('ZIG_EXE') or shutil.which('zig'))
p.add_argument('--out', type=Path, default=base/'out')
p.add_argument('--tests', action='store_true', help='run eleven offline protocol tests')
p.add_argument('--menu', action='store_true', help='build the optional NiohModMenu ASI')
p.add_argument('--package', action='store_true', help='build the preview installer using the private historical BuildInputs')
a = p.parse_args()
if os.name != 'nt' or not a.zig:
    p.error('Use Windows x64 and pass --zig PATH_TO_ZIG.EXE (Zig 0.13.0).')
compiler = Path(a.zig).resolve()
if subprocess.check_output([compiler, 'version'],text=True).strip() != '0.13.0':
    p.error('Expected Zig 0.13.0.')
out = a.out.resolve()
if out.exists() or out.is_relative_to(base/'Nioh2'):
    p.error('Choose a new --out directory outside Nioh2. Existing files are never replaced.')
if a.package and not (base/'Nioh2/EndlessDepths/BuildInputs/StandaloneBase-1.0.3/package.json').is_file():
    p.error('Packaging requires the archived standalone inputs. Omit --package to compile from source.')
game = out/'Nioh2'
ed = game/'EndlessDepths'
sw = game/'SirinWeaponBag'
coop = ed/'Experimental/Coop'
zig = sw/'Tools/python-packages/ziglang/zig.exe'
out.mkdir(parents=True)
for d in ['EndlessDepths/Source','EndlessDepths/Experimental/Coop','SirinWeaponBag/Tools/minhook-1.3.4'] + (['NiohModMenu'] if a.menu else []) + (['EndlessDepths/BuildInputs/StandaloneBase-1.0.3','EndlessDepths/Installer'] if a.package else []):
    shutil.copytree(base/'Nioh2'/d,game/d,ignore=shutil.ignore_patterns('*.o','__pycache__','zig-cache','Reference','Build','BattleBuild','UnifiedBuild'))
for target in ['EndlessDepths/Tools/build_standalone_loader.py']:
    (game/target).parent.mkdir(parents=True,exist_ok=True)
    shutil.copy2(base/'Nioh2'/target,game/target)
if a.package:
    # The old package uses its own immutable Payload/EndlessDepths/Build directory.
    old = Path('EndlessDepths/BuildInputs/StandaloneBase-1.0.3/Payload/EndlessDepths/Build')
    shutil.copytree(base/'Nioh2'/old,game/old)
zig.parent.mkdir(parents=True)
shutil.copy2(compiler,zig)
shutil.copytree(compiler.parent/'lib',zig.parent/'lib')
(sw/'Build').mkdir()
(ed/'Build').mkdir()
env = dict(os.environ,ZIG_GLOBAL_CACHE_DIR=str(sw/'Tools/zig-cache'),ZIG_LOCAL_CACHE_DIR=str(sw/'Build/zig-cache'),PYTHONUTF8='1')
env.pop('PYTHONOPTIMIZE',None)
def run(*argv):
    print('>',subprocess.list2cmdline(list(map(str,argv))),flush=True)
    subprocess.run(argv,check=True,cwd=game,env=env)
for name in ['buffer','hook','trampoline','hde/hde64']:
    run(zig,'cc','-target','x86_64-windows-gnu','-O2','-c',sw/'Tools/minhook-1.3.4/src'/(name+'.c'),'-o',sw/'Build'/(name.replace('/','-')+'.o'))
def script(path,*args):
    run(sys.executable,'-B',path,*args)
# Only the generated recycler source is consumed. The historical v0.6 DLL
# targets older headers, so stop at the original generator/compiler boundary.
battle = coop/'build_battle.py'
prefix, boundary, _ = battle.read_text(encoding='utf-8').partition("\nzig=GAME/'SirinWeaponBag/Tools/python-packages/ziglang/zig.exe'")
if not boundary or 'subprocess.run(' in prefix or not __debug__:
    raise RuntimeError('Check the battle generator boundary and run Python without -O.')
print('> Generate BattleBuild/Source (no historical v0.6 DLL)',flush=True)
generator = coop/'generate_battle_source.py'
generator.write_text(prefix,encoding='utf-8')
script(generator)
script(coop/'build_unified.py')
script(ed/'Tools/build_standalone_loader.py')
# Assemble only the seven preview payload files. Never write to the game folder.
runtime = out/'Runtime'
dest = runtime/'EndlessDepths/Build'
dest.mkdir(parents=True)
for name in ('EndlessRuntime.dll','BossLabels.exe','CoopDisplay.exe','unified-manifest.json'):
    shutil.copy2(coop/'UnifiedBuild'/name,dest/name)
for name in ('Autoload.ini','EndlessDepths.ini'):
    shutil.copy2(base/'Nioh2/EndlessDepths/Defaults'/name,dest/name)
shutil.copy2(ed/'Build/dinput8-standalone.dll',runtime/'dinput8.dll')
if a.tests:
    script(coop/'build_tests.py')
if a.menu:
    (game/'NiohModMenu/Build').mkdir(exist_ok=True)
    script(game/'NiohModMenu/build.py')
    print('Menu:',game/'NiohModMenu/Build/NiohModMenu.asi')
if a.package:
    script(coop/'package_unified.py','--preview')
print('Source-built payload:',runtime)
print('Generated sources:',coop/'UnifiedBuild/Source')
print('Loader:',ed/'Build/dinput8-standalone.dll')
