param([string]$GamePath='',[switch]$ValidateOnly)
Set-StrictMode -Version Latest
$ErrorActionPreference='Stop'
$eventHandle=[IntPtr]::Zero
$testLock=$null
try {
    $expected=Get-Content -LiteralPath (Join-Path $PSScriptRoot 'diagnostic-manifest.json') -Raw -Encoding UTF8 | ConvertFrom-Json
    if($ValidateOnly){ Write-Output ('Diagnostic schema validated: '+$expected.ReleaseVersion); return }
    $games=@(Get-Process nioh2 -ErrorAction SilentlyContinue)
    if($games.Count -ne 1){throw '请先从 Steam 启动一个仁王 2 进程，再运行本工具。'}
    $gameProcess=$games[0]
    $actualRoot=[IO.Path]::GetDirectoryName($gameProcess.Path)
    if($GamePath -and -not [string]::Equals([IO.Path]::GetFullPath($GamePath).TrimEnd('\'),$actualRoot,[StringComparison]::OrdinalIgnoreCase)){throw '指定目录与正在运行的游戏不一致。'}
    $GamePath=$actualRoot
    $build=Join-Path $GamePath 'EndlessDepths/Build'
    $manifestPath=Join-Path $build 'unified-manifest.json'
    $manifest=Get-Content -LiteralPath $manifestPath -Raw -Encoding UTF8 | ConvertFrom-Json
    if($manifest.release_version -ne $expected.ReleaseVersion -or $manifest.sha256 -ne $expected.RuntimeSha256){throw ('请先安装与本测试工具配套的 '+$expected.ReleaseVersion+' 融合版，并重启游戏。')}
    if((Get-FileHash -LiteralPath (Join-Path $build 'EndlessRuntime.dll') -Algorithm SHA256).Hash.ToLowerInvariant() -ne $expected.RuntimeSha256){throw '已安装的运行文件与配套版本校验不符。'}
    $created=$false
    $testLock=[Threading.Mutex]::new($false,('Local\EndlessDepths.DiagnosticTool.'+$gameProcess.Id),[ref]$created)
    if(-not $created){throw '这个游戏进程已经有一个诊断窗口。请回到原窗口，按回车收集结果。'}
    Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class EndlessUnifiedDiagnostic {
 [DllImport("kernel32.dll",CharSet=CharSet.Unicode,SetLastError=true)] public static extern IntPtr OpenEvent(uint access,bool inherit,string name);
 [DllImport("kernel32.dll")] public static extern bool SetEvent(IntPtr handle);
 [DllImport("kernel32.dll")] public static extern bool ResetEvent(IntPtr handle);
 [DllImport("kernel32.dll")] public static extern bool CloseHandle(IntPtr handle);
}
'@
    $eventHandle=[EndlessUnifiedDiagnostic]::OpenEvent(2,$false,('Local\EndlessDepths.Diagnostics.'+$gameProcess.Id))
    if($eventHandle -eq [IntPtr]::Zero){throw '融合版尚未加载，或权限不足。请等到游戏主菜单再试；若游戏以管理员运行，也请以管理员运行本工具。不要同时运行旧 0.4 / 0.5 / 0.6 测试器。'}
    if(-not [EndlessUnifiedDiagnostic]::SetEvent($eventHandle)){throw '无法开启诊断采样。'}
    $results=Join-Path $PSScriptRoot '测试结果'
    [IO.Directory]::CreateDirectory($results)|Out-Null
    $leaf='融合联机测试-'+(Get-Date -Format yyyyMMdd-HHmmss)+'-'+$gameProcess.Id+'-'+[guid]::NewGuid().ToString('N').Substring(0,8)
    $folder=Join-Path $results $leaf
    [IO.Directory]::CreateDirectory($folder)|Out-Null
    Write-Host '融合版诊断已开启；无须注入 DLL，不会替换单机版。' -ForegroundColor Cyan
    Write-Host '双方进入同一常世同行房间，等待全员同版握手；最大起始阶层会显示 ∞。'
    Write-Host '测试 Ctrl+V 战绩、连续 Boss、死亡救援与同行条耗尽返回上方。'
    Write-Host '本次额外采样动作、精力与位置；原版网络仍负责敌人移动。'
    Write-Host '测试结束回到本窗口按回车，或正常关闭游戏，自动打包。'
    $statusPath=Join-Path $build 'battle-status.json'
    $last='';$lastStatus='';$history=[Collections.Generic.List[string]]::new()
    while(-not $gameProcess.HasExited){
        if([Console]::KeyAvailable){$key=[Console]::ReadKey($true);if($key.Key -eq 'Enter'){break}}
        if(Test-Path -LiteralPath $statusPath){
            try {
                $statusText=Get-Content -LiteralPath $statusPath -Raw -Encoding UTF8
                $status=$statusText|ConvertFrom-Json
                if($status.pid -eq $gameProcess.Id){
                    $lastStatus=$statusText
                    $line=if($status.halted){'同行同步已中止；请保留结果，用神篱离开后重新组房。'}elseif($status.ready -and -not $status.armed){'已握手，但本次任务未启用无尽；请返回大厅，等待 ∞ 再进入。'}elseif($status.ready){'已握手，无尽已启用；{0} 人；第 {1} 轮；本轮击破 {2}；状态 {3}' -f $status.members,$status.round,$status.kills,$status.phase}elseif($status.network_context){'已识别原版联机；队伍 {0} 人；等待全员同版握手。' -f $status.members}else{'当前为单机；请进入常世同行房间，等待全员同版握手。'}
                    $line+=' [网络 {0}／同行 {1}；场景 {2}／关卡 {3}]' -f $status.native_network_state,$status.native_expedition,$status.world,$status.floor
                    if($status.diagnostics -and -not $status.ready -and $status.network_context -and -not $status.halted){
                        if($status.world -ne 0){$line+=' 本局按原版运行，请返回大厅等双方显示 ∞。'}
                        elseif($status.hello_mismatches){$line+=' 握手校验不同，请核对双方版本与房间成员。'}
                        elseif($status.peer_bound){$line+=' 已找到队友，握手已发 {0}／已收 {1}。' -f $status.hello_sent,$status.hello_received}
                    }
                    if($line -ne $last){Write-Host $line;$last=$line}
                    if(-not $history.Count -or $history[$history.Count-1] -ne $statusText){$history.Add($statusText)}
                }
            } catch { } # Atomic replacement can briefly contend with a read.
        }
        Start-Sleep -Milliseconds 500
        $gameProcess.Refresh()
    }
    [EndlessUnifiedDiagnostic]::ResetEvent($eventHandle)|Out-Null
    Start-Sleep -Milliseconds 300
    if(-not $lastStatus){throw '未读到本进程状态。请确认融合版已成功加载。'}
    $stream=[IO.File]::Open((Join-Path $build 'unified-events.ndjson'),[IO.FileMode]::Open,[IO.FileAccess]::Read,[IO.FileShare]::ReadWrite)
    $reader=[IO.StreamReader]::new($stream,[Text.Encoding]::UTF8)
    try{$events=$reader.ReadToEnd()}finally{$reader.Dispose();$stream.Dispose()}
    # Ignore a concurrent incomplete final line; retain every complete record.
    $end=$events.LastIndexOf("`n")
    [IO.File]::WriteAllText((Join-Path $folder 'battle-events.ndjson'),$(if($end -ge 0){$events.Substring(0,$end+1)}else{''}),[Text.UTF8Encoding]::new($false))
    Copy-Item -LiteralPath $manifestPath -Destination (Join-Path $folder 'battle-manifest.json')
    [IO.File]::WriteAllText((Join-Path $folder 'battle-status.json'),$lastStatus,[Text.UTF8Encoding]::new($false))
    [IO.File]::WriteAllText((Join-Path $folder 'status-history.ndjson'),(($history|ForEach-Object {($_|ConvertFrom-Json|ConvertTo-Json -Depth 8 -Compress)}) -join "`n"),[Text.UTF8Encoding]::new($false))
    $info=@{Schema=1;Collector='0.7.7';Release=$expected.ReleaseVersion;StartedGame=$false;InjectedDll=$false;CollectedAt=(Get-Date -Format o)}
    [IO.File]::WriteAllText((Join-Path $folder 'collection.json'),($info|ConvertTo-Json),[Text.UTF8Encoding]::new($false))
    $archive=$folder+'.zip'
    Compress-Archive -LiteralPath @(Get-ChildItem -LiteralPath $folder -File|ForEach-Object FullName) -DestinationPath $archive
    Write-Host ('结果已保存：'+$archive) -ForegroundColor Green
    Write-Host '游戏仍保留融合版；可以继续游玩。下次测试不必卸载，也不必重启诊断 DLL。'
} catch {
    Write-Host $_.Exception.Message -ForegroundColor Red
    exit 1
} finally {
    if($eventHandle -ne [IntPtr]::Zero){[EndlessUnifiedDiagnostic]::ResetEvent($eventHandle)|Out-Null;[EndlessUnifiedDiagnostic]::CloseHandle($eventHandle)|Out-Null}
    if($testLock){$testLock.Dispose()}
}
