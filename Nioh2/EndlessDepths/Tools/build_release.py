"""Package only our runtime/overlays/loader; no game assets, trainers, or developer probes."""
import hashlib,json,shutil,zipfile
from pathlib import Path
root=Path(__file__).resolve().parents[1]
version='1.0.4'
stage=root/'Release'/('Nioh2-EndlessDepths-'+version)
stage.mkdir(parents=True,exist_ok=True)
build=root/'Build'
manifest=json.loads((build/'runtime-manifest.json').read_text(encoding='utf-8'))
runtime=build/manifest['dll']
digest=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
assert digest(runtime)==manifest['sha256']
assert not manifest.get('profile',False),'Do not package profiling builds'
source_keys={
 'source':'endless_runtime.cpp','rules':'rules.hpp','props':'arena_props.hpp',
 'signatures':'native_signatures.hpp','entrance':'entrance.hpp','settings':'settings.hpp',
 'catalog':'boss_catalog.hpp','pool_config':'pool_config.hpp','balance':'boss_balance.hpp',
 'names':'boss_names.hpp','label_state':'boss_label_state.hpp','records':'run_records.hpp',
 'record_rules':'run_record_rules.hpp','companion':'companion.hpp','helpers':'start_helpers.hpp',
 'eye':'eye_otakemaru.hpp','uminyudo':'uminyudo.hpp','session':'session_resume.hpp',
 'travel':'fast_travel.hpp','arena_safety':'arena_safety.hpp',
}
for key,name in source_keys.items():assert digest(root/'Source'/name)==manifest[key+'_sha256'],name
for name,expected in manifest.get('extra_headers',{}).items():assert digest(root/'Source'/name)==expected,name
loader_manifest=json.loads((build/'standalone-loader-manifest.json').read_text())
for name,expected in loader_manifest.items():assert digest((build if name.endswith('.dll') else root/'Source')/name)==expected,name
labels_manifest=json.loads((build/'boss-labels-manifest.json').read_text())
assert digest(build/'BossLabels.exe')==labels_manifest['sha256']
assert digest(root/'Source/boss_labels.cpp')==labels_manifest['source_sha256']
for name,expected in labels_manifest.get('extra_headers',{}).items():assert digest(root/'Source'/name)==expected,name
assets={
 'dinput8.dll':build/'dinput8-standalone.dll',
 'EndlessDepths/Build/EndlessRuntime.dll':runtime,
 'EndlessDepths/Build/BossLabels.exe':build/'BossLabels.exe',
}
for target,source in assets.items():
 dest=stage/'Payload'/target;dest.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(source,dest)
payload=stage/'Payload/EndlessDepths/Build'
(payload/'Autoload.ini').write_text('[Autoload]\nEnabled=1\nRuntime=EndlessRuntime.dll\n',encoding='ascii')
(payload/'EndlessDepths.ini').write_text('[Mode]\nMaxExtraSets=0\nRefillJutsu=1\nBlockLoot=1\nRevenge=0\n',encoding='ascii')
entries=[]
for p in sorted((stage/'Payload').rglob('*')):
 if p.is_file():
  rel=p.relative_to(stage/'Payload').as_posix()
  assert rel in {*assets,'EndlessDepths/Build/Autoload.ini','EndlessDepths/Build/EndlessDepths.ini'},rel
  entries.append({'Path':rel,'Sha256':digest(p),'Preserve':rel.endswith('/EndlessDepths.ini')})
package={'Version':version,'GameVersion':'Steam 1.28.08','GameSha256':'d8aedf1a5ba4d5bd5dc5cb84904c60988ad1574c06ed214d254fd0c673aa39a7','RuntimeBuild':manifest['dll'],'Files':entries,'RetiredFiles':['EndlessDepths/Build/BossNumbers.exe',*[f'EndlessDepths/Build/Recorder/{n}' for n in ('EndlessVideo.exe','RecorderGuard.dll','ScreenRecorderLib.dll')]]}
(stage/'package.json').write_text(json.dumps(package,ensure_ascii=False,indent=2),encoding='utf-8')
for name in ('Setup.ps1','Install-Core.psm1'):
 (stage/name).write_text((root/'Installer'/name).read_text(encoding='utf-8-sig'),encoding='utf-8-sig')
for source,target in [('Install.cmd','一键安装.cmd'),('Repair.cmd','修复安装.cmd'),('Uninstall.cmd','一键卸载.cmd')]:shutil.copy2(root/'Installer'/source,stage/target)
instructions=(root/'Installer/说明.txt').read_text(encoding='utf-8-sig')
with (stage/'使用说明.txt').open('w',encoding='utf-8-sig',newline='\r\n') as f:f.write(instructions)
licenses=stage/'Licenses';licenses.mkdir(exist_ok=True)
shutil.copy2(root.parent/'SirinWeaponBag/Tools/minhook-1.3.4/LICENSE.txt',licenses/'MinHook-LICENSE.txt')
(stage/'构建信息.txt').write_text('仁王 2：无尽自定义深层 v'+version+'\n支持版本：Steam 1.28.08（安装时校验）\nRuntime: '+manifest['dll']+'\nSHA256: '+manifest['sha256']+'\n发布内容：加载器、运行库、菜单／计数显示程序、安装器及第三方许可。\n不包含游戏资源、测试血量浮窗、修改器、开发日志或玩家个人配置。\n',encoding='utf-8-sig')
allowed={
 'Payload/'+name for name in (*assets,'EndlessDepths/Build/Autoload.ini','EndlessDepths/Build/EndlessDepths.ini')
}|{'package.json','Setup.ps1','Install-Core.psm1','一键安装.cmd','修复安装.cmd','一键卸载.cmd','使用说明.txt','构建信息.txt','Licenses/MinHook-LICENSE.txt'}
actual={p.relative_to(stage).as_posix() for p in stage.rglob('*') if p.is_file()}
assert actual==allowed,{'unexpected':sorted(actual-allowed),'missing':sorted(allowed-actual)}
archive=stage.with_suffix('.zip')
# with_suffix would truncate dotted semantic version; build the explicit name.
archive=stage.parent/(stage.name+'.zip')
with zipfile.ZipFile(archive,'w',zipfile.ZIP_DEFLATED,compresslevel=9) as z:
 for p in sorted(stage.rglob('*')):
  if p.is_file():z.write(p,stage.name+'/'+p.relative_to(stage).as_posix())
with zipfile.ZipFile(archive) as z:assert z.testzip() is None
(archive.parent/(archive.name+'.sha256')).write_text(digest(archive)+'  '+archive.name+'\n',encoding='utf-8')
print(json.dumps({'zip':str(archive),'bytes':archive.stat().st_size,'sha256':digest(archive)},ensure_ascii=False))
