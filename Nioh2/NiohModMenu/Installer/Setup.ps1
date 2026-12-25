param([string]$GamePath,[switch]$Uninstall,[switch]$ResolveOnly)
$ErrorActionPreference='Stop'
if ($PSVersionTable.PSEdition -eq 'Desktop') {
    $env:PSModulePath=(Join-Path $PSHOME 'Modules')+';'+$env:PSModulePath
}
function Pick-Root {
    $steam=(Get-ItemProperty -Path 'HKCU:\Software\Valve\Steam' -ErrorAction SilentlyContinue).SteamPath
    if ($steam) {
        $libraries=@($steam)
        $vdf=Join-Path $steam 'steamapps/libraryfolders.vdf'
        if (Test-Path -LiteralPath $vdf) {
            foreach ($line in Get-Content -LiteralPath $vdf) {
                if ($line -match '"path"\s+"([^"]+)"') { $libraries+=$Matches[1].Replace('\\','\') }
            }
        }
        foreach ($lib in $libraries) {
            $root=Join-Path $lib 'steamapps/common/Nioh2'
            if (Test-Path -LiteralPath (Join-Path $root 'nioh2.exe')) { return $root }
        }
    }
    Add-Type -AssemblyName System.Windows.Forms
    $dialog=New-Object Windows.Forms.OpenFileDialog
    $dialog.Filter='Nioh 2|nioh2.exe'
    if ($dialog.ShowDialog() -ne 'OK') { throw '已取消' }
    return (Split-Path -Parent $dialog.FileName)
}
if (!$GamePath) { $GamePath=Pick-Root }
$root=(Resolve-Path -LiteralPath $GamePath).Path
$exe=Join-Path $root 'nioh2.exe'
if (@(Get-Process nioh2 -ErrorAction SilentlyContinue).Count) {throw '请先退出仁王 2，再安装或卸载。'}
if ((Get-FileHash -LiteralPath $exe).Hash -ne 'D8AEDF1A5BA4D5BD5DC5CB84904C60988AD1574C06ED214D254FD0C673AA39A7') {throw '当前仅支持 Steam 1.28.08。'}
if ($ResolveOnly) { return $root }
$manifest=Get-Content -Raw -Encoding UTF8 -LiteralPath (Join-Path $PSScriptRoot 'package.json') | ConvertFrom-Json
$stateFile=Join-Path $root 'NiohModMenu/installed-v1.json'
$old=@{}
if(Test-Path -LiteralPath $stateFile){
    foreach ($r in (Get-Content -Raw -Encoding UTF8 -LiteralPath $stateFile | ConvertFrom-Json)) {$old[$r.Path]=$r}
}
function Target([string]$name) {
    if ($name -notmatch '^(d3d9\.dll|scripts/NiohModMenu\.asi|NiohModMenu/Manifests/(ROOM|endless-depths|jiehuo-icon|weapon-bag)\.json)$'){throw "未知安装项目 $name"}
    $full=[IO.Path]::GetFullPath((Join-Path $root $name))
    if (!$full.StartsWith($root.TrimEnd('\')+'\',[StringComparison]::OrdinalIgnoreCase)){throw '安装目标越界'}
    $cursor=$full
    while($cursor -ne $root){
        if(Test-Path -LiteralPath $cursor){
            if((Get-Item -LiteralPath $cursor -Force).Attributes -band [IO.FileAttributes]::ReparsePoint){throw "安装路径是链接 $cursor"}
        }
        $cursor=Split-Path -Parent $cursor
    }
    return $full
}
function Hash([string]$path){(Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash}
if($Uninstall){
    foreach($r in $old.Values){
        $to=Target $r.Path
        if($r.Owned -and (Test-Path -LiteralPath $to) -and ((Hash $to) -ne $r.Hash)){throw "文件已被修改，请核对 $to"}
    }
    foreach($r in $old.Values){$to=Target $r.Path;if($r.Owned -and (Test-Path -LiteralPath $to)){Remove-Item -LiteralPath $to}}
    if(Test-Path -LiteralPath $stateFile){Remove-Item -LiteralPath $stateFile}
    Write-Host '框架已卸载，玩家设置保留。';return
}
$plan=@()
foreach($file in $manifest.Files){
    $to=Target $file.Path
    $from=Join-Path (Join-Path $PSScriptRoot 'Payload') $file.Path
    if((Hash $from) -ne $file.Hash){throw "安装包校验失败 $from"}
    $exists=Test-Path -LiteralPath $to
    $current=if($exists){Hash $to}else{''}
    $prior=$old[$file.Path]
    if($exists -and $current -ne $file.Hash -and (!$prior -or !$prior.Owned -or $prior.Hash -ne $current)){throw "有其他版本或其他 Mod 使用 $to。请保留现有文件并核对来源。"}
    $owned=if($prior){[bool]$prior.Owned}else{!$exists}
    $plan += [pscustomobject]@{Path=$file.Path;Hash=$file.Hash;Owned=$owned;From=$from;To=$to;Write=($file.Hash -ne $current)}
}
# Save replaced framework files until the entire installation has committed.
$tmp=Join-Path ([IO.Path]::GetTempPath()) ('NiohModMenu-'+[guid]::NewGuid())
New-Item -ItemType Directory -Path $tmp | Out-Null
$changed=@()
try{
    foreach($f in $plan){
        if(!$f.Write){continue}
        [IO.Directory]::CreateDirectory((Split-Path -Parent $f.To)) | Out-Null
        $backup=$null
        if(Test-Path -LiteralPath $f.To){$backup=Join-Path $tmp ([guid]::NewGuid().ToString());Copy-Item -LiteralPath $f.To -Destination $backup}
        $changed+=@{File=$f.To;Backup=$backup}
        Copy-Item -LiteralPath $f.From -Destination $f.To -Force
        if((Hash $f.To) -ne $f.Hash){throw "复制失败 $($f.Path)"}
    }
    $rows=@($plan | Select-Object Path,Hash,Owned)
    foreach($name in $old.Keys){if($name -notin $rows.Path){$rows+=$old[$name]}}
    $json=ConvertTo-Json -InputObject $rows
    $tempState=$stateFile+'.'+[guid]::NewGuid()
    [IO.File]::WriteAllText($tempState,$json)
    if([IO.File]::Exists($stateFile)){[IO.File]::Replace($tempState,$stateFile,($tempState+'.old'))}else{[IO.File]::Move($tempState,$stateFile)}
}catch{
    [array]::Reverse($changed)
    foreach($f in $changed){if($f.Backup){Copy-Item -LiteralPath $f.Backup -Destination $f.File -Force}elseif(Test-Path -LiteralPath $f.File){Remove-Item -LiteralPath $f.File}}
    throw
}finally{
    foreach($f in $changed){if($f.Backup -and (Test-Path -LiteralPath $f.Backup)){Remove-Item -LiteralPath $f.Backup}}
    if($tempState -and (Test-Path -LiteralPath $tempState)){Remove-Item -LiteralPath $tempState}
    if($tempState -and (Test-Path -LiteralPath ($tempState+'.old'))){Remove-Item -LiteralPath ($tempState+'.old')}
    Remove-Item -LiteralPath $tmp
}
Write-Host '安装完成。从 Steam 启动，在系统菜单第三项选择 MOD 设置。'
