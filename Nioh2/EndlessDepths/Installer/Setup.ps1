param([ValidateSet('Install','Repair','Uninstall')][string]$Action='Install',[string]$GamePath='',[switch]$NoUI)
$ErrorActionPreference='Stop'
Import-Module (Join-Path $PSScriptRoot 'Install-Core.psm1') -Force
function Find-Game {
    $candidates = @((Join-Path $PSScriptRoot '..'),$PSScriptRoot)
    $steam = (Get-ItemProperty -LiteralPath 'HKCU:\Software\Valve\Steam' -ErrorAction SilentlyContinue).SteamPath
    if ($steam) {
        $libraries = @($steam)
        $vdf = Join-Path $steam 'steamapps/libraryfolders.vdf'
        if (Test-Path -LiteralPath $vdf) {
            $text = Get-Content -LiteralPath $vdf -Raw
            foreach ($match in [regex]::Matches($text,'"path"\s+"([^"]+)"')) { $libraries += $match.Groups[1].Value.Replace('\\','\') }
        }
        foreach ($library in $libraries) { $candidates += Join-Path $library 'steamapps/common/Nioh2' }
    }
    $found = @($candidates | ForEach-Object { [IO.Path]::GetFullPath($_) } | Select-Object -Unique | Where-Object { Test-Path -LiteralPath (Join-Path $_ 'nioh2.exe') -PathType Leaf })
    if ($found.Count -eq 1) { return $found[0] }
    if ($NoUI) { throw 'Specify -GamePath pointing to the folder containing nioh2.exe.' }
    Add-Type -AssemblyName System.Windows.Forms
    $dialog = New-Object Windows.Forms.FolderBrowserDialog
    $dialog.Description = '请选择含 nioh2.exe 的仁王 2 游戏文件夹'
    if ($dialog.ShowDialog() -ne [Windows.Forms.DialogResult]::OK) { throw '已取消。' }
    return $dialog.SelectedPath
}
try {
    if (@(Get-Process nioh2,BossLabels,BossNumbers,EndlessVideo -ErrorAction SilentlyContinue).Count) { throw '请先退出仁王 2，等待相关后台助手关闭后重试。' }
    if (-not $GamePath) { $GamePath = Find-Game }
    if ($Action -eq 'Install') {
        $result = Install-EndlessDepths -Root $GamePath -Package $PSScriptRoot
        $message = "安装完成。直接从 Steam 启动游戏即可。`n请保持离线；奈落狱深处选择 ∞ 或 31-35 进入。`nBoss 池与玩家预设会自动保存。"
    } elseif ($Action -eq 'Repair') {
        $result = Repair-EndlessDepths -Root $GamePath -Package $PSScriptRoot
        $message = "修复并安装完成。直接从 Steam 启动游戏即可。`n旧版无需再卸载；Boss 池与记录已保留。"
        if ($result.PSObject.Properties['RecoveryBackup']) { $message += "`n修复前的 DLL 与安装记录备份：" + $result.RecoveryBackup }
    } else {
        $result = Uninstall-EndlessDepths -Root $GamePath
        $message = '卸载完成，安装前的文件已还原。Boss 池配置和记录已保留。'
    }
    $result | ConvertTo-Json
    Write-Host $message
    if (-not $NoUI) { Add-Type -AssemblyName System.Windows.Forms; [Windows.Forms.MessageBox]::Show($message,'仁王 2：无尽自定义深层 v1.0.3') | Out-Null }
    exit 0
} catch {
    $errorMessage = $_.Exception.Message
    if ($Action -ne 'Repair' -and $errorMessage -match '(Managed file changed since installation; restore it first: dinput8\.dll|Files changed after installation; nothing removed:.*dinput8\.dll)') {
        $errorMessage += "`n请退出游戏后运行本包的 修复安装.cmd。它会先备份当前 DLL，再完成修复和升级，无需先卸载旧版。`n请保留 EndlessDepths/Install 目录。"
    }
    Write-Host $errorMessage -ForegroundColor Red
    if (-not $NoUI) { Add-Type -AssemblyName System.Windows.Forms; [Windows.Forms.MessageBox]::Show($errorMessage,'未完成',0,16) | Out-Null }
    exit 1
}
