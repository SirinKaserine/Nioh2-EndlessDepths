"""Produce a portable, explicit opt-in battle test; never replace solo files."""
from pathlib import Path
import hashlib
import json
import zipfile

HERE=Path(__file__).resolve().parent
ROOT=HERE.parents[1]
BUILD=HERE/'BattleBuild'
manifest=json.loads((BUILD/'battle-manifest.json').read_text(encoding='utf-8'))
dll=BUILD/manifest['dll']
assert manifest['experiment']=='coop-battle-test' and manifest['gameplay_enabled']
assert hashlib.sha256(dll.read_bytes()).hexdigest()==manifest['sha256']
for name,expected in manifest['sources'].items():
    assert hashlib.sha256((HERE/name).read_bytes()).hexdigest()==expected,name
for name,expected in manifest['stage_sources'].items():
    assert hashlib.sha256((BUILD/'Source'/name).read_bytes()).hexdigest()==expected,name
version=manifest['version']
assert version=='0.6'
bom=b'\xef\xbb\xbf'
files={dll.name:dll.read_bytes(),
       'battle-manifest.json':(BUILD/'battle-manifest.json').read_bytes(),
       'Battle-Control.ps1':bom+(HERE/'Battle-Control.ps1').read_bytes().removeprefix(bom),
       '使用说明.txt':bom+(HERE/'battle-readme.txt').read_bytes().removeprefix(bom)}
for name,sha in manifest['helpers'].items():
    assert name=='CoopDisplay.exe'
    data=(BUILD/name).read_bytes()
    assert hashlib.sha256(data).hexdigest()==sha
    files[name]=data
for name,action in [('一键战斗测试','Run'),('一键收集结果','Collect'),('查看状态','Status')]:
    files[name+'.cmd']=('@echo off\r\nchcp 65001 >nul\r\npowershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0Battle-Control.ps1" -Action '+action+'\r\npause\r\n').encode('ascii')
folder=ROOT/'Release'/('Coop-Battle-Test-'+version)
folder.mkdir(exist_ok=True)
for name,data in files.items():
    target=folder/name
    if target.exists() and target.read_bytes()!=data:
        raise RuntimeError('Refusing to overwrite a previously staged test file: '+str(target))
    target.write_bytes(data)
output=ROOT/'Release'/('Nioh2-EndlessDepths-Coop-Battle-Test-'+version+'.zip')
with zipfile.ZipFile(output,'w',zipfile.ZIP_DEFLATED) as z:
    for name,data in files.items():z.writestr(folder.name+'/'+name,data)
with zipfile.ZipFile(output) as z:
    assert z.testzip() is None and len(z.namelist())==len(files)
    assert not any('dinput8' in n.lower() or 'EndlessDepths.ini' in n for n in z.namelist())
    for name,data in files.items():assert z.read(folder.name+'/'+name)==data
result={'file':str(output),'sha256':hashlib.sha256(output.read_bytes()).hexdigest(),
        'bytes':output.stat().st_size,'files':list(files),'gameplay_enabled':True,
        'temporary_opt_in':True,'native_install_changed':False,'cross_pc_battle_validated':False}
(BUILD/'package-validation.json').write_text(json.dumps(result,indent=2,ensure_ascii=False)+'\n',encoding='utf-8')
print(json.dumps(result,ensure_ascii=True))
