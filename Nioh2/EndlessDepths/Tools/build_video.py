import argparse,hashlib,json,os,subprocess,shutil
from pathlib import Path
r=Path(__file__).resolve().parents[1];g=r.parent
ap=argparse.ArgumentParser();ap.add_argument('--output',default='Recorder');a=ap.parse_args()
assert a.output.replace('-','').isalnum()
b=r/'Build'/a.output;b.mkdir(exist_ok=True)
lib=r/'Research/ScreenRecorderLib.7.0.1/build/x64/ScreenRecorderLib.dll'
shutil.copy2(lib,b/'ScreenRecorderLib.dll')
env=dict(os.environ,ZIG_GLOBAL_CACHE_DIR=str(g/'SirinWeaponBag/Tools/zig-cache'),ZIG_LOCAL_CACHE_DIR=str(r/'Build/zig-cache'))
objects=[g/'SirinWeaponBag/Build'/n for n in ('buffer.o','hook.o','trampoline.o','hde-hde64.o')]
subprocess.run([str(g/'SirinWeaponBag/Tools/python-packages/ziglang/zig.exe'),'c++','-target','x86_64-windows-gnu','-std=c++17','-O2','-shared',str(r/'Source/recorder_guard.cpp'),*map(str,objects),'-o',str(b/'RecorderGuard.dll'),'-lmfuuid','-lole32'],env=env,check=True)
subprocess.run([r'C:\Windows\Microsoft.NET\Framework64\v4.0.30319\csc.exe','/nologo','/optimize+','/platform:x64','/target:winexe','/out:'+str(b/'EndlessVideo.exe'),'/reference:'+str(b/'ScreenRecorderLib.dll'),str(r/'Source/endless_video.cs')],check=True)
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
(r/'Build/video-manifest.json').write_text(json.dumps({'directory':a.output,'files':{p.name:sha(p) for p in (b/'EndlessVideo.exe',b/'RecorderGuard.dll',b/'ScreenRecorderLib.dll')},'sources':{n:sha(r/'Source'/n) for n in ('endless_video.cs','recorder_guard.cpp')}},indent=2))
print('Video helper built; isolated hardware encoder guard enabled.')
