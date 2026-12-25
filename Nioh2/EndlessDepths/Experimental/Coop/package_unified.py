"""Package staged builds only. Never installs, launches, or modifies user data."""
from pathlib import Path
import argparse
import hashlib
import json
import shutil
import zipfile

HERE=Path(__file__).resolve().parent
ROOT=HERE.parents[1]
RELEASE=ROOT/'Release'
# Immutable packaging inputs survive removal of obsolete release installers.
OLD=ROOT/'BuildInputs/StandaloneBase-1.0.3'
parser=argparse.ArgumentParser()
parser.add_argument('--build-dir',type=Path,default=HERE/'UnifiedBuild',help='Verified immutable build to package without recompiling peer fingerprints')
parser.add_argument('--preview',action='store_true',help='Package the 1.2 community menu preview separately')
parser.add_argument('--release',action='store_true',help='Publish the verified runtime with normal-use documentation and no diagnostic launcher')
args=parser.parse_args()
BUILD=args.build_dir.resolve()
assert not (args.preview and args.release)
release_version='1.2.0-preview.1' if args.preview else ('1.1.0' if args.release else '1.1.0-beta.8')
PACKAGE=RELEASE/('Nioh2-EndlessDepths-'+release_version)
DIAG=PACKAGE/'Diagnostic'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()

def copy(source,target):
    target.parent.mkdir(parents=True,exist_ok=True)
    shutil.copy2(source,target)

def write(target,text,bom=False):
    target.parent.mkdir(parents=True,exist_ok=True)
    target.write_text(text,encoding='utf-8-sig' if bom else 'utf-8')

manifest=json.loads((BUILD/'unified-manifest.json').read_text())
assert (manifest['release_version'],manifest['version'])==(('1.2.0-preview.1','0.8.0') if args.preview else ('1.1.0-beta.8','0.7.7'))
assert manifest['sha256']==sha(BUILD/'EndlessRuntime.dll')
validation_path=ROOT/'Reports/beta8-live-validation.json'
validation=None
if validation_path.exists():
    candidate=json.loads(validation_path.read_text(encoding='utf-8-sig'))
    if candidate['runtime_sha256']==manifest['sha256'] and candidate['helpers']==manifest['helpers']:
        validation=candidate
if args.release:
    assert validation and validation.get('two_player_live'), 'Release requires the matching paired-session audit'
for name,digest in manifest['helpers'].items():assert sha(BUILD/name)==digest
for name,digest in manifest['presentation_sources'].items():assert sha(ROOT/'Source'/name)==digest
cmd_environment=b'setlocal\r\nset "PSModulePath=%SystemRoot%\\System32\\WindowsPowerShell\\v1.0\\Modules;%PSModulePath%"\r\n'
for name in ('一键安装.cmd','一键卸载.cmd','修复安装.cmd'):
    launcher=(OLD/name).read_bytes().replace(b'\r\n',b'\n').replace(b'\n',b'\r\n')
    (PACKAGE/name).parent.mkdir(parents=True,exist_ok=True)
    (PACKAGE/name).write_bytes(launcher.replace(b'@echo off\r\n',b'@echo off\r\n'+cmd_environment,1))
for source in (OLD/'Licenses').rglob('*'):
    if source.is_file() and source.name=='MinHook-LICENSE.txt':copy(source,PACKAGE/'Licenses'/source.name)
base=json.loads((OLD/'package.json').read_text(encoding='utf-8-sig'))
retired=['EndlessDepths/Build/BossNumbers.exe',*[f'EndlessDepths/Build/Recorder/{name}' for name in ('EndlessVideo.exe','RecorderGuard.dll','ScreenRecorderLib.dll')]]
for row in base['Files']:
    if row['Path'] in retired:continue
    source=OLD/'Payload'/row['Path']
    assert sha(source)==row['Sha256']
    copy(source,PACKAGE/'Payload'/row['Path'])
for name in ('EndlessRuntime.dll','CoopDisplay.exe','BossLabels.exe','unified-manifest.json'):
    copy(BUILD/name,PACKAGE/'Payload/EndlessDepths/Build'/name)
copy(ROOT/'Installer/Install-Core.psm1',PACKAGE/'Install-Core.psm1')
setup=(ROOT/'Installer/Setup.ps1').read_text(encoding='utf-8-sig')
setup=setup.replace('nioh2,BossLabels,BossNumbers,EndlessVideo','nioh2,BossLabels,BossNumbers,EndlessVideo,CoopDisplay')
setup=setup.replace('请保持离线；奈落狱深处选择 ∞ 或 31-35 进入。','单机选择 ∞ 或 31-35；联机请全员安装同版，常世同行握手后选择 ∞。')
setup=setup.replace('v1.0.3','v'+release_version)
if args.release:
    setup=setup.replace('Boss 池与玩家预设会自动保存。','旧版已管理文件会自动升级和清理，Boss 池与战绩会保留。')
write(PACKAGE/'Setup.ps1',setup,True)
copy(HERE/('release-readme.txt' if args.release else 'unified-readme.txt'),PACKAGE/'使用说明.txt')
solo=(ROOT/'Installer/说明.txt').read_text(encoding='utf-8-sig')
solo=solo[solo.index('\n铃鹿设置\n')+1:solo.index('\n卸载\n')]
write(PACKAGE/'单机功能说明.txt','以下功能用于单机模式。安装和联机进入方法请看“使用说明.txt”。\n\n'+solo)
write(PACKAGE/'Payload/EndlessDepths/Build/EndlessDepths.ini','[Mode]\nMaxExtraSets=0\nRefillJutsu=1\nBlockLoot=1\nRevenge=0\n')
preserved={r['Path'] for r in base['Files'] if r['Preserve']}
files=[{'Path':p.relative_to(PACKAGE/'Payload').as_posix(),'Sha256':sha(p),'Preserve':p.relative_to(PACKAGE/'Payload').as_posix() in preserved}
       for p in sorted((PACKAGE/'Payload').rglob('*')) if p.is_file()]
assert len(files)==7
assert not any(f['Path'] in retired or '/Recorder/' in f['Path'] for f in files)
release={'Version':release_version,'GameVersion':base['GameVersion'],'GameSha256':base['GameSha256'],
         'RuntimeBuild':'unified-'+manifest['version'],'RuntimeReleaseVersion':manifest['release_version'],
         'Beta':not args.release,'LiveTested':bool(validation and validation.get('two_player_live')),'Files':files,'RetiredFiles':retired}
release['LiveValidation']={'LocalModeDispatch':bool(validation and validation.get('local_mode_dispatch')),
                          'TwoPlayer':bool(validation and validation.get('two_player_live')),'ThreePlayer':False}
if args.release:
    release['SupersededReleaseFiles']=json.loads((ROOT/'BuildInputs/SupersededReleaseFiles-beta8.json').read_text(encoding='utf-8'))
write(PACKAGE/'package.json',json.dumps(release,indent=2)+'\n')
scope=validation['summary'] if validation else '代码及离线验证版本；尚未进行游戏内融合验证。'
write(PACKAGE/'构建信息.txt',release_version+' / unified 0.7.7\n'+scope+
      '\n核心沿用双机测试对应的 beta.8 构建，内部版本为 1.1.0-beta.8。\nRuntime SHA256: '+manifest['sha256']+'\n')

if args.preview:
    write(PACKAGE/'构建信息.txt',release_version+' / unified '+manifest['version']+'\n双人及三人离线状态机测试。新版双机实战待测。\nRuntime SHA256: '+manifest['sha256']+'\n')
    readme=(HERE/'release-readme.txt').read_text(encoding='utf-8-sig')
    readme=readme.replace('1.1.0','1.2.0-preview.1')
    readme=readme[:readme.index('验证与兼容范围')]+readme[readme.index('性能\n',readme.index('验证与兼容范围')):]
    readme=readme.replace('游戏目录 EndlessDepths/Release 内，能够逐文件校验的旧 beta.8 发布文件也会自动清理。','')
    write(PACKAGE/'使用说明.txt','无尽自定义深层 1.2.0 预览版\n双方均须安装相同版本。单练独立保存，常用池请在编辑结束后确认保存。\n'+readme)
    path=PACKAGE/'单机功能说明.txt'
    text=path.read_text(encoding='utf-8').replace('每次修改自动保存','单练独立保存。玩家预设编辑完成后确认保存').replace('自动保存；','确认保存；')
    write(path,text)
if not args.release:
    write(DIAG/'Unified-Diagnostic.ps1',(HERE/'Unified-Diagnostic.ps1').read_text(encoding='utf-8-sig'),True)
    write(DIAG/'diagnostic-manifest.json',json.dumps({'Schema':1,'ReleaseVersion':manifest['release_version'],'RuntimeSha256':manifest['sha256']},indent=2)+'\n')
    (PACKAGE/'一键测试.cmd').write_bytes(b'@echo off\r\n'+cmd_environment+b'powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0Diagnostic\\Unified-Diagnostic.ps1"\r\npause\r\n')
# Explicit contents so that re-packaging after a test cannot ship player logs or records.
allowed=['一键安装.cmd','一键卸载.cmd','修复安装.cmd','使用说明.txt','单机功能说明.txt','构建信息.txt',
         'package.json','Setup.ps1','Install-Core.psm1','Licenses/MinHook-LICENSE.txt']
if not args.release:
    allowed+=['一键测试.cmd','Diagnostic/Unified-Diagnostic.ps1','Diagnostic/diagnostic-manifest.json']
allowed += ['Payload/'+r['Path'] for r in files]
archive=RELEASE/(PACKAGE.name+'.zip')
with zipfile.ZipFile(archive,'w',zipfile.ZIP_DEFLATED,compresslevel=9) as z:
    for name in allowed:z.write(PACKAGE/name,PACKAGE.name+'/'+name)
with zipfile.ZipFile(archive) as z:assert z.testzip() is None
digest=sha(archive)
write(RELEASE/(archive.name+'.sha256'),digest+'  '+archive.name+'\n')
reports=[{'archive':str(archive),'sha256':digest,'files':len(allowed),'bytes':archive.stat().st_size}]
(BUILD/'package-report.json').write_text(json.dumps(reports,indent=2)+'\n')
print(json.dumps(reports))
