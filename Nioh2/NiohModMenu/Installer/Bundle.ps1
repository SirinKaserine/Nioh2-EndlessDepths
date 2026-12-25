param([string]$GamePath,[switch]$Uninstall)
$ErrorActionPreference='Stop'
if ($PSVersionTable.PSEdition -eq 'Desktop') {
    $env:PSModulePath=(Join-Path $PSHOME 'Modules')+';'+$env:PSModulePath
}
$menu=Join-Path $PSScriptRoot 'Framework/Setup.ps1'
$depths=Join-Path $PSScriptRoot 'Endless/Setup.ps1'
$root=& $menu -GamePath $GamePath -ResolveOnly
$wheel=Join-Path $root 'SirinWeaponBag/Installed/SirinWeaponBag.dll'
$backup=Join-Path $root 'NiohModMenu/WeaponBag-original.dll'
$patch=Join-Path $PSScriptRoot 'Adapters/SirinWeaponBag.dll'
$meta=Get-Content -Encoding UTF8 -Raw -LiteralPath (Join-Path $PSScriptRoot 'Adapters/wheel.json') | ConvertFrom-Json
function Digest($p){(Get-FileHash -LiteralPath $p -Algorithm SHA256).Hash}
function CheckedPath($p){
    while($p -ne $root){
        if((Test-Path -LiteralPath $p) -and ((Get-Item -LiteralPath $p -Force).Attributes -band [IO.FileAttributes]::ReparsePoint)){throw "安装路径是链接 $p"}
        $p=Split-Path -Parent $p
        if(!$p){throw '安装路径越界'}
    }
}
CheckedPath $wheel
CheckedPath $backup
if((Digest $patch) -ne $meta.Patched){throw '换武适配文件校验失败。'}
$wheelHash=if(Test-Path -LiteralPath $wheel){Digest $wheel}else{''}
if((Test-Path -LiteralPath $backup) -and (Digest $backup) -ne $meta.Original){throw '换武备份版本有差异，请核对备份。'}
function Install-Atomic($src,$dst){
    $tmp=$dst+'.'+[guid]::NewGuid().ToString('N')
    try{
        [IO.File]::Copy($src,$tmp)
        if((Digest $tmp) -ne (Digest $src)){throw '文件复制校验失败'}
        if([IO.File]::Exists($dst)){[IO.File]::Replace($tmp,$dst,$tmp+'.old');Remove-Item -LiteralPath ($tmp+'.old')}else{[IO.File]::Move($tmp,$dst)}
    }finally{if(Test-Path -LiteralPath $tmp){Remove-Item -LiteralPath $tmp}}
}
if($Uninstall){
    if(Test-Path -LiteralPath $backup){
        if($wheelHash -ne $meta.Patched -and $wheelHash -ne $meta.Original){throw '换武已由其他软件更新，请先核对。'}
        if($wheelHash -eq $meta.Patched){Install-Atomic $backup $wheel}
        Remove-Item -LiteralPath $backup
    }
    & $depths -Action Uninstall -GamePath $root -NoUI
    if($LASTEXITCODE){throw '无尽深层卸载未完成。'}
    & $menu -GamePath $root -Uninstall
    return
}
& $menu -GamePath $root
& $depths -Action Install -GamePath $root -NoUI
if($LASTEXITCODE){throw '设置框架已安装，无尽深层安装未完成。请查看上方信息。'}
if($wheelHash -eq $meta.Original){
    if(!(Test-Path -LiteralPath $backup)){Install-Atomic $wheel $backup}
    Install-Atomic $patch $wheel
    Write-Host '已为现有换武安装实时设置适配。'
}elseif($wheelHash -and $wheelHash -ne $meta.Patched){
    Write-Host '检测到其他版本的换武，保留其原文件。'
}
