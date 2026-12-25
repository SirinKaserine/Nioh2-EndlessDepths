param([ValidateSet('Load','Stop','Status','Run')][string]$Action='Status',
 [ValidateRange(0,900)][int]$RunSeconds=0)
$ErrorActionPreference='Stop'
if(-not [Environment]::Is64BitProcess){throw 'Run this tool with 64-bit Windows PowerShell.'}
$games=@(Get-Process nioh2 -ErrorAction SilentlyContinue)
if($games.Count -ne 1){throw 'Start exactly one Steam Nioh 2 process first.'}
$gameProcess=$games[0]
if(-not $gameProcess.Path){throw 'Cannot inspect game. Run this tool at the same privilege level as the game.'}
$gamePath=$gameProcess.Path
$expectedExe='D8AEDF1A5BA4D5BD5DC5CB84904C60988AD1574C06ED214D254FD0C673AA39A7'
if((Get-FileHash -LiteralPath $gamePath -Algorithm SHA256).Hash -ne $expectedExe){throw 'Unsupported nioh2.exe; Steam 1.28.08 verified executable required.'}
$payload=if(Test-Path -LiteralPath (Join-Path $PSScriptRoot 'Build/probe-manifest.json')){Join-Path $PSScriptRoot 'Build'}else{$PSScriptRoot}
$manifest=Get-Content -LiteralPath (Join-Path $payload 'probe-manifest.json') -Raw | ConvertFrom-Json
if($manifest.dll -notmatch '^CoopProbe(V[0-9]+)?\.dll$'){throw 'Unexpected probe filename.'}
$dll=[IO.Path]::GetFullPath((Join-Path $payload $manifest.dll))
if($manifest.experiment -ne 'coop-probe-only' -or $manifest.gameplay_enabled -ne $false -or
 (Get-FileHash -LiteralPath $dll -Algorithm SHA256).Hash -ne $manifest.sha256){throw 'Probe payload checksum mismatch.'}
if($Action -eq 'Status'){
 $loaded=@($gameProcess.Modules | Where-Object {$_.ModuleName -eq $manifest.dll})
 if($loaded.Count -gt 0 -and (Get-FileHash -LiteralPath $loaded[0].FileName -Algorithm SHA256).Hash -eq $manifest.sha256){$payload=Split-Path -Parent $loaded[0].FileName}
 $status=Join-Path $payload 'coop-status.json'
 if(Test-Path -LiteralPath $status){
  $text=Get-Content -LiteralPath $status -Raw
  $report=$text | ConvertFrom-Json
  if($report.pid -ne $gameProcess.Id){'Stale report from a previous game process. Start the diagnostic for this game session.'}else{$text}
 }else{'No status report yet.'}
 return
}
Add-Type -TypeDefinition @'
using System;
using System.Diagnostics;
using System.IO;
using System.Runtime.InteropServices;
using System.ComponentModel;
using System.Text;
using System.Threading;
using System.Security.Cryptography;
public static class EndlessCoopProbeLoader {
 [DllImport("kernel32.dll",SetLastError=true)] static extern IntPtr OpenProcess(uint access,bool inherit,int pid);
 [DllImport("kernel32.dll",SetLastError=true)] static extern bool CloseHandle(IntPtr handle);
 [DllImport("kernel32.dll",CharSet=CharSet.Unicode,SetLastError=true)] static extern IntPtr OpenEvent(uint access,bool inherit,string name);
 [DllImport("kernel32.dll",SetLastError=true)] static extern bool SetEvent(IntPtr handle);
 [DllImport("kernel32.dll",CharSet=CharSet.Unicode)] static extern IntPtr GetModuleHandle(string name);
 [DllImport("kernel32.dll",CharSet=CharSet.Ansi,ExactSpelling=true)] static extern IntPtr GetProcAddress(IntPtr module,string name);
 [DllImport("kernel32.dll",CharSet=CharSet.Unicode,SetLastError=true)] static extern bool GetModuleHandleEx(uint flags,IntPtr address,out IntPtr module);
 [DllImport("kernel32.dll",CharSet=CharSet.Unicode)] static extern uint GetModuleFileName(IntPtr module,StringBuilder path,int size);
 [DllImport("kernel32.dll",SetLastError=true)] static extern IntPtr VirtualAllocEx(IntPtr process,IntPtr address,UIntPtr size,uint allocation,uint protect);
 [DllImport("kernel32.dll",SetLastError=true)] static extern bool VirtualFreeEx(IntPtr process,IntPtr address,UIntPtr size,uint kind);
 [DllImport("kernel32.dll",SetLastError=true)] static extern bool WriteProcessMemory(IntPtr process,IntPtr address,byte[] data,UIntPtr size,out UIntPtr written);
 [DllImport("kernel32.dll",SetLastError=true)] static extern IntPtr CreateRemoteThread(IntPtr process,IntPtr attributes,UIntPtr stack,IntPtr entry,IntPtr parameter,uint flags,IntPtr id);
 [DllImport("kernel32.dll",SetLastError=true)] static extern uint WaitForSingleObject(IntPtr handle,uint timeout);
 [DllImport("kernel32.dll",SetLastError=true)] static extern bool GetExitCodeThread(IntPtr handle,out uint code);
 [DllImport("kernel32.dll",CharSet=CharSet.Unicode,SetLastError=true)] static extern IntPtr LoadLibraryEx(string filename,IntPtr file,uint flags);
 [DllImport("kernel32.dll")] static extern bool FreeLibrary(IntPtr module);
 static bool HasStopEvent(int pid){
  var handle=OpenEvent(0x100000,false,"Local\\EndlessDepths.CoopProbe.Stop."+pid);
  if(handle==IntPtr.Zero)return false;CloseHandle(handle);return true;
 }
 static string Hash(string file){using(var hash=SHA256.Create())using(var stream=File.OpenRead(file)){return BitConverter.ToString(hash.ComputeHash(stream)).Replace("-","");}}
 static uint InvokeExport(int pid,ProcessModule remote,string name){
  IntPtr image=LoadLibraryEx(remote.FileName,IntPtr.Zero,1);
  if(image==IntPtr.Zero)throw new Win32Exception();
  IntPtr entry;
  try{var proc=GetProcAddress(image,name);if(proc==IntPtr.Zero)throw new InvalidOperationException("Probe restart export missing.");entry=new IntPtr(remote.BaseAddress.ToInt64()+proc.ToInt64()-image.ToInt64());}
  finally{FreeLibrary(image);}
  var process=OpenProcess(0x43a,false,pid);if(process==IntPtr.Zero)throw new Win32Exception();IntPtr thread=IntPtr.Zero;
  try{thread=CreateRemoteThread(process,IntPtr.Zero,UIntPtr.Zero,entry,IntPtr.Zero,0,IntPtr.Zero);if(thread==IntPtr.Zero)throw new Win32Exception();
   if(WaitForSingleObject(thread,10000)!=0)throw new TimeoutException("Probe control call pending.");uint code;if(!GetExitCodeThread(thread,out code))throw new Win32Exception();return code;
  }finally{if(thread!=IntPtr.Zero)CloseHandle(thread);CloseHandle(process);}
 }
 public static bool Stop(int pid){
  var handle=OpenEvent(2,false,"Local\\EndlessDepths.CoopProbe.Stop."+pid);
  if(handle==IntPtr.Zero)return false;
  try{if(!SetEvent(handle))throw new Win32Exception();return true;}finally{CloseHandle(handle);}
 }
 public static string Load(int pid,string dll,string expectedHash){
  var target=Process.GetProcessById(pid);
  foreach(ProcessModule module in target.Modules)if(String.Equals(module.ModuleName,Path.GetFileName(dll),StringComparison.OrdinalIgnoreCase)){
   if(!String.Equals(Hash(module.FileName),expectedHash,StringComparison.OrdinalIgnoreCase))throw new InvalidOperationException("Loaded probe checksum mismatch.");
   if(InvokeExport(pid,module,"QueryCoopProbe")==0){
    if(HasStopEvent(pid)){Stop(pid);for(int i=0;i<50&&HasStopEvent(pid);++i)Thread.Sleep(100);if(HasStopEvent(pid))throw new TimeoutException("Previous diagnostic still stopping.");}
    if(InvokeExport(pid,module,"StartCoopProbe")==0)throw new InvalidOperationException("Cannot restart diagnostic worker.");
   }
   return module.FileName;
  }
  if(HasStopEvent(pid)){Stop(pid);for(int i=0;i<50&&HasStopEvent(pid);++i)Thread.Sleep(100);if(HasStopEvent(pid))throw new TimeoutException("Previous diagnostic still stopping.");Thread.Sleep(100);}
  var entry=GetProcAddress(GetModuleHandle("kernel32.dll"),"LoadLibraryW");
  IntPtr owner;
  if(entry==IntPtr.Zero||!GetModuleHandleEx(6,entry,out owner))throw new Win32Exception();
  var path=new StringBuilder(32768);if(GetModuleFileName(owner,path,path.Capacity)==0)throw new Win32Exception();
  IntPtr remoteOwner=IntPtr.Zero;
  foreach(ProcessModule module in target.Modules)if(String.Equals(Path.GetFileName(module.FileName),Path.GetFileName(path.ToString()),StringComparison.OrdinalIgnoreCase)){remoteOwner=module.BaseAddress;break;}
  if(remoteOwner==IntPtr.Zero)throw new InvalidOperationException("System loader module missing.");
  var remoteEntry=new IntPtr(remoteOwner.ToInt64()+entry.ToInt64()-owner.ToInt64());
  var process=OpenProcess(0x43a,false,pid);if(process==IntPtr.Zero)throw new Win32Exception();
  IntPtr allocation=IntPtr.Zero,thread=IntPtr.Zero;bool finished=false;
  try{
   var bytes=Encoding.Unicode.GetBytes(dll+"\0");var length=new UIntPtr((uint)bytes.Length);
   allocation=VirtualAllocEx(process,IntPtr.Zero,length,0x3000,4);if(allocation==IntPtr.Zero)throw new Win32Exception();
   UIntPtr written;if(!WriteProcessMemory(process,allocation,bytes,length,out written)||written.ToUInt64()!=(ulong)bytes.Length)throw new Win32Exception();
   thread=CreateRemoteThread(process,IntPtr.Zero,UIntPtr.Zero,remoteEntry,allocation,0,IntPtr.Zero);if(thread==IntPtr.Zero)throw new Win32Exception();
   finished=WaitForSingleObject(thread,10000)==0;
   if(!finished)throw new TimeoutException("System loader still pending; path allocation retained until process exit.");
   target.Refresh();bool found=false;
   foreach(ProcessModule module in target.Modules)if(String.Equals(module.FileName,dll,StringComparison.OrdinalIgnoreCase))found=true;
   if(!found)throw new InvalidOperationException("Probe did not load.");
  }finally{
   if(thread!=IntPtr.Zero)CloseHandle(thread);
   if(allocation!=IntPtr.Zero&&(finished||thread==IntPtr.Zero))VirtualFreeEx(process,allocation,UIntPtr.Zero,0x8000);
   CloseHandle(process);
  }
  return dll;
 }
}
'@
if($Action -eq 'Stop'){
 [EndlessCoopProbeLoader]::Stop($gameProcess.Id)
}else{
 $controllerMutex=$null
 if($Action -eq 'Run'){
  $created=$false;$controllerMutex=[Threading.Mutex]::new($false,('Local\EndlessDepths.CoopProbe.Controller.'+$gameProcess.Id),[ref]$created)
  if(-not $created){$controllerMutex.Dispose();Write-Host '一键诊断已在另一个窗口运行，请回到原窗口。';return}
 }
 try{$actualDll=[EndlessCoopProbeLoader]::Load($gameProcess.Id,$dll,$manifest.sha256)}catch{if($controllerMutex){$controllerMutex.Dispose()};throw}
 $payload=Split-Path -Parent $actualDll
 if($Action -eq 'Load'){'Diagnostic running (existing worker reused, or stopped worker restarted).';return}
 Write-Host '诊断已启动。这是原版联机诊断，不是联机无尽战斗版。' -ForegroundColor Cyan
 Write-Host '双方进入同一常世同行密码房，先停留大厅，确认显示“诊断通信成功”后再选原版26层。'
 Write-Host '完成落命、救援和同行条耗尽测试后，回到本窗口按回车，自动结束并打包结果。'
 Write-Host '不用另外点击 Start、Status 或 Stop；关闭游戏也会自动收集结果。'
 $lastText='';$lastReport=$null;$started=Get-Date;$runError=$null;$observedRunning=$false
 try{
  while($true){
   if(-not (Get-Process -Id $gameProcess.Id -ErrorAction SilentlyContinue)){break}
   $statusFile=Join-Path $payload 'coop-status.json'
   if(Test-Path -LiteralPath $statusFile){
    try{$snapshot=Get-Content -LiteralPath $statusFile -Raw | ConvertFrom-Json}catch{$snapshot=$null}
    if($snapshot -and $snapshot.pid -eq $gameProcess.Id){
     if($snapshot.stopped){if($observedRunning){break}}
     else{
      $observedRunning=$true;$lastReport=$snapshot
      $display=if($snapshot.compatibility_mismatch){'双方诊断版本不一致，请都换用同一份新版包。'}
       elseif($snapshot.handshake_ready){'游戏已连接 {0} 人；诊断通信成功，演练 {1}/6 组；正在记录原版游戏流程。' -f $snapshot.party_members,$snapshot.rehearsal_groups}
       elseif($snapshot.party_members -ge 2 -and -not $snapshot.peer_bound){'游戏已连接 {0} 人；正在识别队友，诊断握手尚未成功。' -f $snapshot.party_members}
       elseif($snapshot.party_members -ge 2){'游戏已连接 {0} 人；等待队友启动同版本诊断。' -f $snapshot.party_members}
       else{'等待同行队伍；原版已连接人数：{0}' -f $snapshot.party_members}
      if($display -ne $lastText){Write-Host $display;$lastText=$display}
     }
    }
   }
   if($RunSeconds -gt 0 -and ((Get-Date)-$started).TotalSeconds -ge $RunSeconds){break}
   if(-not $observedRunning -and ((Get-Date)-$started).TotalSeconds -gt 60){throw 'Diagnostic initialization did not finish. See collected log.'}
   if($RunSeconds -eq 0 -and [Console]::KeyAvailable){$key=[Console]::ReadKey($true);if($key.Key -eq [ConsoleKey]::Enter){break}}
   Start-Sleep -Milliseconds 500
  }
 }catch{$runError=$_.Exception.Message}
 finally{
  [void][EndlessCoopProbeLoader]::Stop($gameProcess.Id)
  for($attempt=0;$attempt -lt 30;$attempt++){
   $done=$false
   try{$current=Get-Content -LiteralPath (Join-Path $payload 'coop-status.json') -Raw | ConvertFrom-Json;$done=$current.stopped -and $current.pid -eq $gameProcess.Id}catch{}
   if($done -or -not(Get-Process -Id $gameProcess.Id -ErrorAction SilentlyContinue)){break}
   Start-Sleep -Milliseconds 100
  }
  $resultRoot=Join-Path $PSScriptRoot '诊断结果';[void][IO.Directory]::CreateDirectory($resultRoot)
  $stamp=(Get-Date -Format 'yyyyMMdd-HHmmss')+'-'+$gameProcess.Id+'-'+[Guid]::NewGuid().ToString('N').Substring(0,8)
  $resultFolder=Join-Path $resultRoot $stamp;[void][IO.Directory]::CreateDirectory($resultFolder)
  foreach($name in @('coop-status.json','coop-probe.ndjson','probe-manifest.json')){
   $inputFile=Join-Path $payload $name
   if(Test-Path -LiteralPath $inputFile){Copy-Item -LiteralPath $inputFile -Destination (Join-Path $resultFolder $name)}
  }
  @{gameplay_enabled=$false;pid=$gameProcess.Id;last_observed_status=$lastReport;controller_error=$runError} |
   ConvertTo-Json -Depth 8 | Set-Content -LiteralPath (Join-Path $resultFolder 'summary.json') -Encoding UTF8
  $archive=Join-Path $resultRoot ('联机诊断-'+$stamp+'.zip')
  try{
   Compress-Archive -LiteralPath @(Get-ChildItem -LiteralPath $resultFolder -File | ForEach-Object {$_.FullName}) -DestinationPath $archive
   Write-Host ('诊断已停止。请将这个结果压缩包发回：'+$archive) -ForegroundColor Green
  }finally{if($controllerMutex){$controllerMutex.Dispose()}}
 }
 if($runError){throw $runError}
}
