param([ValidateSet('Run','Load','Status','Collect')][string]$Action='Run')
$ErrorActionPreference='Stop'
if(-not [Environment]::Is64BitProcess){throw 'Use 64-bit Windows PowerShell.'}
$payload=if(Test-Path -LiteralPath (Join-Path $PSScriptRoot 'BattleBuild/battle-manifest.json')){Join-Path $PSScriptRoot 'BattleBuild'}else{$PSScriptRoot}
$manifest=Get-Content -LiteralPath (Join-Path $payload 'battle-manifest.json') -Raw | ConvertFrom-Json
if($manifest.experiment -ne 'coop-battle-test' -or -not $manifest.gameplay_enabled -or $manifest.dll -notmatch '^EndlessCoopBattleV[0-9]+\.dll$'){throw 'Unexpected battle manifest.'}
$dll=[IO.Path]::GetFullPath((Join-Path $payload $manifest.dll))
if((Get-FileHash -LiteralPath $dll).Hash -ne $manifest.sha256){throw 'Battle DLL checksum mismatch.'}
foreach($helper in $manifest.helpers.PSObject.Properties){
 if($helper.Name -ne 'CoopDisplay.exe'){throw 'Unexpected helper name.'}
 if((Get-FileHash -LiteralPath (Join-Path $payload $helper.Name)).Hash -ne $helper.Value){throw 'Co-op display checksum mismatch.'}
}
function Export-BattleResult([string]$Folder,[int]$GameId){
 $root=Join-Path $PSScriptRoot '测试结果';[void][IO.Directory]::CreateDirectory($root)
 $stamp=(Get-Date -Format 'yyyyMMdd-HHmmss')+'-'+$GameId+'-'+[guid]::NewGuid().ToString('N').Substring(0,8)
 $stage=Join-Path $root $stamp;[void][IO.Directory]::CreateDirectory($stage)
 foreach($name in @('battle-manifest.json','battle-status.json','battle-events.ndjson')){
  $file=Join-Path $Folder $name;if(Test-Path -LiteralPath $file){Copy-Item -LiteralPath $file -Destination (Join-Path $stage $name)}
 }
 $archive=Join-Path $root ('联机战斗测试-'+$stamp+'.zip')
 Compress-Archive -LiteralPath @(Get-ChildItem -LiteralPath $stage -File | ForEach-Object FullName) -DestinationPath $archive
 Write-Host ('结果已打包：'+$archive) -ForegroundColor Green
 Write-Host '本次只是收集日志；战斗模块会在退出游戏后释放。重启游戏即可恢复原有单机自动加载。'
 return $archive
}
if($Action -eq 'Collect'){
 $sessionFile=Join-Path $PSScriptRoot 'last-session.json';$sessionId=0
 if(Test-Path -LiteralPath $sessionFile){
  $previous=Get-Content -LiteralPath $sessionFile -Raw | ConvertFrom-Json
  if($previous.sha256 -eq $manifest.sha256 -and (Test-Path -LiteralPath (Join-Path $previous.folder 'battle-events.ndjson'))){$payload=$previous.folder;$sessionId=[int]$previous.pid}
 }
 if(-not (Test-Path -LiteralPath (Join-Path $payload 'battle-events.ndjson'))){throw '本包还没有测试日志，请先运行一键战斗测试。'}
 Export-BattleResult $payload $sessionId;return
}
$games=@(Get-Process nioh2 -ErrorAction SilentlyContinue)
if($games.Count -ne 1){throw '先从 Steam 启动一个仁王 2，再运行测试。'}
$gameProcess=$games[0];$gameId=$gameProcess.Id
if(-not $gameProcess.Path){throw '无法读取游戏，请使用与游戏相同的管理员权限运行。'}
if((Get-FileHash -LiteralPath $gameProcess.Path).Hash -ne $manifest.game_sha256){throw '仅支持已校验的 Steam 1.28.08 游戏。'}
$loaded=@($gameProcess.Modules | Where-Object ModuleName -eq $manifest.dll)
if($loaded.Count){
 if((Get-FileHash -LiteralPath $loaded[0].FileName).Hash -ne $manifest.sha256){throw '已加载其他构建，请正常重启游戏后再试。'}
 $payload=Split-Path -Parent $loaded[0].FileName
}
if($Action -eq 'Status'){
 $file=Join-Path $payload 'battle-status.json'
 if(Test-Path -LiteralPath $file){Get-Content -LiteralPath $file -Raw}else{'尚未启动本测试。'}
 return
}
Add-Type -TypeDefinition @'
using System;
using System.Diagnostics;
using System.Runtime.InteropServices;
using System.ComponentModel;
using System.Text;
using System.IO;
using System.Threading;
public static class EndlessBattleLoader {
 [DllImport("kernel32.dll",SetLastError=true)] static extern IntPtr OpenProcess(uint access,bool inherit,int pid);
 [DllImport("kernel32.dll")] static extern bool CloseHandle(IntPtr handle);
 [DllImport("kernel32.dll",SetLastError=true)] static extern bool ReadProcessMemory(IntPtr p,IntPtr a,byte[] data,UIntPtr size,out UIntPtr got);
 [DllImport("kernel32.dll",CharSet=CharSet.Unicode)] static extern IntPtr OpenEvent(uint access,bool inherit,string name);
 [DllImport("kernel32.dll")] static extern bool SetEvent(IntPtr handle);
 [DllImport("kernel32.dll",CharSet=CharSet.Unicode)] static extern IntPtr OpenMutex(uint access,bool inherit,string name);
 [DllImport("kernel32.dll",CharSet=CharSet.Unicode)] static extern IntPtr GetModuleHandle(string name);
 [DllImport("kernel32.dll",CharSet=CharSet.Ansi,ExactSpelling=true)] static extern IntPtr GetProcAddress(IntPtr module,string name);
 [DllImport("kernel32.dll",CharSet=CharSet.Unicode)] static extern bool GetModuleHandleEx(uint flags,IntPtr address,out IntPtr module);
 [DllImport("kernel32.dll",CharSet=CharSet.Unicode)] static extern uint GetModuleFileName(IntPtr module,StringBuilder path,int size);
 [DllImport("kernel32.dll",SetLastError=true)] static extern IntPtr VirtualAllocEx(IntPtr p,IntPtr a,UIntPtr n,uint type,uint protect);
 [DllImport("kernel32.dll",SetLastError=true)] static extern bool VirtualFreeEx(IntPtr p,IntPtr a,UIntPtr n,uint type);
 [DllImport("kernel32.dll",SetLastError=true)] static extern bool WriteProcessMemory(IntPtr p,IntPtr a,byte[] data,UIntPtr n,out UIntPtr written);
 [DllImport("kernel32.dll",SetLastError=true)] static extern IntPtr CreateRemoteThread(IntPtr p,IntPtr attributes,UIntPtr stack,IntPtr entry,IntPtr parameter,uint flags,IntPtr id);
 [DllImport("kernel32.dll")] static extern uint WaitForSingleObject(IntPtr handle,uint timeout);
 static byte[] Read(IntPtr p,long address,int n){var b=new byte[n];UIntPtr got;if(address<65536||!ReadProcessMemory(p,new IntPtr(address),b,new UIntPtr((uint)n),out got)||got.ToUInt64()!=(ulong)n)throw new InvalidOperationException("Cannot verify game state.");return b;}
 static bool ExistsMutex(string name){var h=OpenMutex(0x100000,false,name);if(h==IntPtr.Zero)return false;CloseHandle(h);return true;}
 public static bool Signal(string name){var h=OpenEvent(2,false,name);if(h==IntPtr.Zero)return false;try{return SetEvent(h);}finally{CloseHandle(h);}}
 public static void Load(int id,string dll){
  var target=Process.GetProcessById(id);var p=OpenProcess(0x43a,false,id);if(p==IntPtr.Zero)throw new Win32Exception();
  IntPtr allocation=IntPtr.Zero,thread=IntPtr.Zero;bool finished=false;
  try{
   long image=target.MainModule.BaseAddress.ToInt64();long owner=BitConverter.ToInt64(Read(p,image+0x1e19c90,8),0);
   if(BitConverter.ToInt32(Read(p,owner+0x21b8,4),0)!=0)throw new InvalidOperationException("Please leave the mission and return to the world map or Expedition lobby first.");
   // Stop the read-only legacy diagnostic and the solo runtime cooperatively.
   Signal("Local\\EndlessDepths.CoopProbe.Stop."+id);
   Signal("Local\\EndlessDepths.Runtime.Stop."+id);
   for(int i=0;i<100&&ExistsMutex("Local\\EndlessDepths.Runtime.Lock."+id);++i)Thread.Sleep(100);
   if(ExistsMutex("Local\\EndlessDepths.Runtime.Lock."+id))throw new InvalidOperationException("Solo runtime has not stopped. Exit the game normally and retry; no DLL was injected.");
   var entry=GetProcAddress(GetModuleHandle("kernel32.dll"),"LoadLibraryW");IntPtr ownerModule;
   if(entry==IntPtr.Zero||!GetModuleHandleEx(6,entry,out ownerModule))throw new Win32Exception();
   var path=new StringBuilder(32768);if(GetModuleFileName(ownerModule,path,path.Capacity)==0)throw new Win32Exception();
   IntPtr remoteOwner=IntPtr.Zero;
   foreach(ProcessModule m in target.Modules)if(String.Equals(Path.GetFileName(m.FileName),Path.GetFileName(path.ToString()),StringComparison.OrdinalIgnoreCase)){remoteOwner=m.BaseAddress;break;}
   if(remoteOwner==IntPtr.Zero)throw new InvalidOperationException("System loader not found.");
   var data=Encoding.Unicode.GetBytes(dll+"\0");var n=new UIntPtr((uint)data.Length);
   allocation=VirtualAllocEx(p,IntPtr.Zero,n,0x3000,4);if(allocation==IntPtr.Zero)throw new Win32Exception();
   UIntPtr written;if(!WriteProcessMemory(p,allocation,data,n,out written)||written.ToUInt64()!=(ulong)data.Length)throw new Win32Exception();
   thread=CreateRemoteThread(p,IntPtr.Zero,UIntPtr.Zero,new IntPtr(remoteOwner.ToInt64()+entry.ToInt64()-ownerModule.ToInt64()),allocation,0,IntPtr.Zero);
   if(thread==IntPtr.Zero)throw new Win32Exception();finished=WaitForSingleObject(thread,10000)==0;
   if(!finished)throw new TimeoutException("Game loader is pending; do not start another copy.");
  }finally{if(thread!=IntPtr.Zero)CloseHandle(thread);if(allocation!=IntPtr.Zero&&(thread==IntPtr.Zero||finished))VirtualFreeEx(p,allocation,UIntPtr.Zero,0x8000);CloseHandle(p);}
 }
}
'@
$controller=$null
if($Action -eq 'Run'){
 $created=$false;$controller=[Threading.Mutex]::new($false,('Local\EndlessDepths.CoopBattle.Controller.'+$gameId),[ref]$created)
 if(-not $created){$controller.Dispose();Write-Host '测试窗口已打开，请回到原窗口。';return}
}
try{
 if(-not $loaded.Count){[EndlessBattleLoader]::Load($gameId,$dll)}
 @{pid=$gameId;folder=$payload;sha256=$manifest.sha256} | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $PSScriptRoot 'last-session.json') -Encoding UTF8
 $statusFile=Join-Path $payload 'battle-status.json';$snapshot=$null
 for($i=0;$i -lt 100;$i++){
  if(Test-Path -LiteralPath $statusFile){try{$candidate=Get-Content -LiteralPath $statusFile -Raw | ConvertFrom-Json;if($candidate.pid -eq $gameId -and $candidate.dll -eq $manifest.dll){$snapshot=$candidate}}catch{}}
  if($snapshot -and $snapshot.stage -ne 0){break};Start-Sleep -Milliseconds 100
 }
 if(-not $snapshot -or $snapshot.stage -ne 2){throw '战斗测试未启动。请查看 battle-events.ndjson；正常重启游戏可恢复单机版。'}
 if($Action -eq 'Load'){$snapshot | ConvertTo-Json;return}
 Write-Host '联机无尽战斗测试 0.6 已启动（实际修改战斗）。' -ForegroundColor Cyan
 Write-Host '双方运行同一包，创建 Steam 常世同行密码房。等待显示全员握手成功，再选原版 26 层进入。'
 Write-Host '仅测试房接管 26 层：全 61 名随机、补给、抗雷、禁止掉落。上方允许用神篱离开。'
 Write-Host '替身术不再补给；每 3 次击破恢复 20% 同行条。战绩按 Steam 账号同步。'
 Write-Host '本轮重点：大岳丸动作和血条、连续 4 名 Boss、全队返回上方后计次并开始下一轮。'
 Write-Host '地图及碰撞 Mod 需双方一致；这版不自动验证地图。初次测试建议原版场地。'
 Write-Host '按回车仅收集结果，不中途卸载战斗代码；退出游戏后也会自动打包。'
 Write-Host '测试完正常退出并重启游戏，恢复原有单机版。不要再运行 v0.4。'
 $last=''
 while(Get-Process -Id $gameId -ErrorAction SilentlyContinue){
  try{$current=Get-Content -LiteralPath $statusFile -Raw | ConvertFrom-Json}catch{$current=$null}
  if($current -and $current.pid -eq $gameId){
   $phases=@('等待握手','等待下一组','等待全员准备','加载敌人','战斗中','等待全队返回准备区','已停止')
   $phaseName=if($current.phase -ge 0 -and $current.phase -lt $phases.Count){$phases[$current.phase]}else{'等待状态'}
   $line=if($current.halted){'测试已暂停推进：请保留当前结果并正常退出游戏。原因见 battle-events.ndjson。'}
    elseif($current.ready){'握手成功；{0} 人；第 {1} 轮，第 {2} 组，本轮击破 {3}；{4}。' -f $current.members,$current.round,$current.batch,$current.kills,$phaseName}
    else{'等待同版本队友握手；当前原版队伍 {0} 人。' -f $current.members}
   if($line -ne $last){Write-Host $line;$last=$line}
  }
  if([Console]::KeyAvailable -and [Console]::ReadKey($true).Key -eq [ConsoleKey]::Enter){break}
  Start-Sleep -Milliseconds 500
 }
 Export-BattleResult $payload $gameId
}catch{
 Write-Host $_.Exception.Message -ForegroundColor Red
 if(Test-Path -LiteralPath (Join-Path $payload 'battle-events.ndjson')){Export-BattleResult $payload $gameId | Out-Null}
 throw
}finally{if($controller){$controller.Dispose()}}
