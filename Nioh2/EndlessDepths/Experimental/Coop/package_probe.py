from pathlib import Path
import hashlib
import json
import zipfile

HERE=Path(__file__).resolve().parent
ROOT=HERE.parents[1]
manifest=json.loads((HERE/'Build/probe-manifest.json').read_text())
dll=HERE/'Build'/manifest['dll']
assert hashlib.sha256(dll.read_bytes()).hexdigest()==manifest['sha256']
files={dll.name:dll.read_bytes(),'probe-manifest.json':(HERE/'Build/probe-manifest.json').read_bytes(),
       'Probe-Control.ps1':b'\xef\xbb\xbf'+(HERE/'Probe-Control.ps1').read_bytes().removeprefix(b'\xef\xbb\xbf'),
       '使用说明.txt':b'\xef\xbb\xbf'+(HERE/'diagnostic-readme.txt').read_bytes()}
for name,action in [('Start-Diagnostic','Run'),('Stop-Diagnostic','Stop'),('Status','Status')]:
 files[name+'.cmd']=('@echo off\r\npowershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0Probe-Control.ps1" -Action '+action+'\r\npause\r\n').encode('ascii')
files['一键联机诊断.cmd']=('@echo off\r\nchcp 65001 >nul\r\npowershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0Probe-Control.ps1" -Action Run\r\npause\r\n').encode('ascii')
release=ROOT/'Release'/'Nioh2-EndlessDepths-Coop-Diagnostic-0.4.zip'
with zipfile.ZipFile(release,'w',zipfile.ZIP_DEFLATED) as archive:
 for name,data in files.items():archive.writestr('Coop-Diagnostic-0.4/'+name,data)
with zipfile.ZipFile(release) as archive:
 assert archive.testzip() is None
 assert len(archive.namelist())==8
 assert not any('dinput8' in name.lower() for name in archive.namelist())
report={'file':str(release),'sha256':hashlib.sha256(release.read_bytes()).hexdigest(),'bytes':release.stat().st_size,'files':list(files),'gameplay_enabled':False,'native_install_changed':False}
(HERE/'Build/package-validation.json').write_text(json.dumps(report,indent=2,ensure_ascii=False)+'\n',encoding='utf-8')
print(json.dumps(report,ensure_ascii=True))
