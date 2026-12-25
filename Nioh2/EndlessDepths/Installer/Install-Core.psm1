Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

function Get-EDHash([string]$Path) {
    if (Test-Path -LiteralPath $Path -PathType Leaf) { return (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash.ToLowerInvariant() }
    return $null
}
function Test-EDSharedLoader([string]$Hash) {
    # These verified shared loaders load the configured EndlessRuntime.dll alongside other Mods.
    return $Hash -in @('7561da9c14dd22018882b671fe9b6e162b21b4ba4943828bc3166d5efce5281b',
                        'dab6264cd87cf3146ffc5c697e1baf3c27f43e5ad10464b391cb6d79d79244cf',
                        'cd909243dac96fbbe8143b59455ab0e27265761c408d22609ae4c18a9537d951')
}
function Get-EDPath([string]$Root, [string]$Relative) {
    $fullRoot = [IO.Path]::GetFullPath($Root).TrimEnd('\')
    if ([IO.Path]::IsPathRooted($Relative) -or $Relative -match '(^|[\\/])\.\.([\\/]|$)' -or $Relative.Contains(':')) { throw 'Unsafe relative path.' }
    $target = [IO.Path]::GetFullPath((Join-Path $fullRoot $Relative))
    if (-not $target.StartsWith($fullRoot + '\', [StringComparison]::OrdinalIgnoreCase)) { throw 'Path escapes selected folder.' }
    $probe = $target
    while ($probe) {
        if (Test-Path -LiteralPath $probe) {
            if ((Get-Item -LiteralPath $probe -Force).Attributes -band [IO.FileAttributes]::ReparsePoint) { throw "Links are not supported: $probe" }
        }
        $parent = [IO.Path]::GetDirectoryName($probe)
        if ($parent -eq $probe) { break }; $probe = $parent
    }
    return $target
}
function Assert-EDOwned([string]$Relative) {
    if ($Relative -notin @('dinput8.dll','dinput8.endless-original.dll','EndlessDepths/Build/EndlessRuntime.dll','EndlessDepths/Build/BossLabels.exe','EndlessDepths/Build/CoopDisplay.exe','EndlessDepths/Build/unified-manifest.json','EndlessDepths/Build/BossNumbers.exe','EndlessDepths/Build/Autoload.ini','EndlessDepths/Build/EndlessDepths.ini','EndlessDepths/Build/Recorder/EndlessVideo.exe','EndlessDepths/Build/Recorder/RecorderGuard.dll','EndlessDepths/Build/Recorder/ScreenRecorderLib.dll')) { throw "Unknown managed file: $Relative" }
}
function Set-EDJson([string]$Path, $Value) {
    $temp = $Path + '.tmp'
    [IO.File]::WriteAllText($temp, ($Value | ConvertTo-Json -Depth 10), [Text.UTF8Encoding]::new($false))
    Move-Item -LiteralPath $temp -Destination $Path -Force
}
function Read-EDState([string]$Root) {
    $path = Get-EDPath $Root 'EndlessDepths/Install/state.json'
    if (-not (Test-Path -LiteralPath $path)) { return $null }
    $state = Get-Content -LiteralPath $path -Raw -Encoding UTF8 | ConvertFrom-Json
    if ($state.Schema -ne 1 -or -not [string]::Equals($state.Root,[IO.Path]::GetFullPath($Root).TrimEnd('\'),[StringComparison]::OrdinalIgnoreCase)) { throw 'Installation state does not match this folder.' }
    foreach ($entry in $state.Files) {
        Assert-EDOwned $entry.Path
        $null = Get-EDPath $Root $entry.Path
        if ($entry.Backup) {
            if ($entry.Backup -notmatch '^EndlessDepths/Install/Backups/[a-f0-9]{32}\.bin$') { throw 'Invalid backup path.' }
            if ((Get-EDHash (Get-EDPath $Root $entry.Backup)) -ne $entry.BackupHash) { throw "Backup is missing or changed: $($entry.Path)" }
        }
    }
    return $state
}
function Remove-EDSupersededReleases([string]$Root,[string]$Package,$Manifest) {
    if (-not $Manifest.PSObject.Properties['SupersededReleaseFiles']) { return 0 }
    $removed = 0
    $folders = @{}
    $sourceRoot = [IO.Path]::GetFullPath($Package).TrimEnd('\')
    foreach ($file in $Manifest.SupersededReleaseFiles) {
        try {
            # Release cleanup is restricted to known packages under this game.
            # Each individual file must still match the published old bytes.
            if ($file.Path -notmatch '^EndlessDepths/Release/(Nioh2-EndlessDepths-(?:1\.\d+\.\d+(?:-beta\.\d+(?:-setup\.\d+)?)?|Unified-Diagnostic-0\.7\.\d+))(?:\.zip(?:\.sha256)?|/.+)$') { throw 'Invalid superseded release path.' }
            $releaseName = $Matches[1]
            if ($file.Path -match '(^|/)(测试结果|诊断结果)(/|$)' -or $file.Sha256 -notmatch '^[a-f0-9]{64}$') { throw 'Invalid superseded release entry.' }
            $target = Get-EDPath $Root $file.Path
            if ($target.StartsWith($sourceRoot + '\', [StringComparison]::OrdinalIgnoreCase)) { continue }
            if ((Get-EDHash $target) -ne $file.Sha256) { continue }
            Remove-Item -LiteralPath $target -Force
            ++$removed
            if ($file.Path.StartsWith('EndlessDepths/Release/' + $releaseName + '/')) {
                $limit = Get-EDPath $Root ('EndlessDepths/Release/' + $releaseName)
                $parent = [IO.Path]::GetDirectoryName($target)
                while ($parent -eq $limit -or $parent.StartsWith($limit + '\', [StringComparison]::OrdinalIgnoreCase)) {
                    $folders[$parent] = $true
                    $parent = [IO.Path]::GetDirectoryName($parent)
                }
            }
        } catch {
            Write-Warning ('Installation succeeded; old package cleanup skipped a file: ' + $_.Exception.Message)
        }
    }
    foreach ($folder in @($folders.Keys | Sort-Object Length -Descending)) {
        try {
            if ((Test-Path -LiteralPath $folder -PathType Container) -and
                @(Get-ChildItem -LiteralPath $folder -Force).Count -eq 0) {
                Remove-Item -LiteralPath $folder -Force
            }
        } catch { Write-Warning ('Old package folder retained: ' + $folder) }
    }
    return $removed
}
function Install-EndlessDepths([string]$Root,[string]$Package) {
    $Root = [IO.Path]::GetFullPath($Root).TrimEnd('\')
    $exe = Get-EDPath $Root 'nioh2.exe'
    $manifest = Get-Content -LiteralPath (Get-EDPath $Package 'package.json') -Raw -Encoding UTF8 | ConvertFrom-Json
    if ((Get-EDHash $exe) -ne $manifest.GameSha256) { throw 'Unsupported nioh2.exe. This package requires Steam Nioh 2 1.28.08.' }
    $old = Read-EDState $Root
    $records = @(); if ($old) { $records = @($old.Files) }
    $sharedHash = Get-EDHash (Get-EDPath $Root 'dinput8.dll')
    $sharedLoader = Test-EDSharedLoader $sharedHash
    $plan = @(); $seen = @{}
    foreach ($asset in $manifest.Files) {
        Assert-EDOwned $asset.Path
        if ($seen.ContainsKey($asset.Path)) { throw 'Duplicate payload path.' }; $seen[$asset.Path]=$true
        $source = Get-EDPath $Package ('Payload/' + $asset.Path)
        if ((Get-EDHash $source) -ne $asset.Sha256) { throw "Package checksum mismatch: $($asset.Path)" }
        $target = Get-EDPath $Root $asset.Path
        if (Test-Path -LiteralPath $target -PathType Container) { throw "A directory occupies the required file path: $($asset.Path)" }
        if ($asset.Preserve -and (Test-Path -LiteralPath $target)) { continue }
        $prior = @($records | Where-Object Path -eq $asset.Path)
        if ($prior.Count -gt 1) { throw 'Duplicate installation record.' }
        if ($asset.Path -eq 'dinput8.dll' -and $sharedLoader) { continue }
        if ($prior.Count -and (Get-EDHash $target) -ne $prior[0].InstalledHash) { throw "Managed file changed since installation; restore it first: $($asset.Path)" }
        if ($prior.Count -and $prior[0].InstalledHash -eq $asset.Sha256) { continue }
        if ($asset.Path -eq 'dinput8.dll' -and -not $prior.Count) {
            $currentHash = Get-EDHash $target
            if ($currentHash -and $currentHash -ne $asset.Sha256) {
                $chain = Get-EDPath $Root 'dinput8.endless-original.dll'
                if (Test-Path -LiteralPath $chain) { throw 'An existing dinput8.endless-original.dll must be resolved before installation.' }
                $plan += [pscustomobject]@{Path='dinput8.endless-original.dll';Source=$target;Hash=$currentHash;Preserve=$false}
            }
        }
        $plan += [pscustomobject]@{Path=$asset.Path;Source=$source;Hash=$asset.Sha256;Preserve=[bool]$asset.Preserve}
    }
    # Explicitly retired helpers are removed only when previously managed and
    # unchanged. Retain their original backup records for a correct uninstall.
    if ($manifest.PSObject.Properties.Name -contains 'RetiredFiles') {
        foreach ($relative in $manifest.RetiredFiles) {
            if ($relative -notin @('EndlessDepths/Build/BossNumbers.exe','EndlessDepths/Build/Recorder/EndlessVideo.exe','EndlessDepths/Build/Recorder/RecorderGuard.dll','EndlessDepths/Build/Recorder/ScreenRecorderLib.dll')) { throw "Unknown retired helper: $relative" }
            if ($seen.ContainsKey($relative)) { throw 'Duplicate or conflicting retired payload path.' }; $seen[$relative]=$true
            $target = Get-EDPath $Root $relative
            $prior = @($records | Where-Object Path -eq $relative)
            if ($prior.Count -gt 1) { throw 'Duplicate installation record.' }
            if (-not $prior.Count) { continue } # Never delete an unmanaged tool.
            if (Test-Path -LiteralPath $target -PathType Container) { throw "A directory occupies the retired helper path: $relative" }
            $hash = Get-EDHash $target
            if ($hash -and $hash -ne $prior[0].InstalledHash) { throw "Retired helper changed since installation; nothing removed: $relative" }
            if (-not $hash -and -not $prior[0].InstalledHash) { continue }
            $plan += [pscustomobject]@{Path=$relative;Source=$null;Hash=$null;Preserve=$false}
        }
    }
    $installFolder = Get-EDPath $Root 'EndlessDepths/Install'
    $backupFolder = Get-EDPath $Root 'EndlessDepths/Install/Backups'
    [IO.Directory]::CreateDirectory($backupFolder) | Out-Null
    $rollback = @(); $next = @($records)
    try {
        # Snapshot all touched paths before the first payload write.
        foreach ($op in $plan) {
            $target = Get-EDPath $Root $op.Path
            $backup = $null; $hash = Get-EDHash $target
            if ($hash) {
                $backup = 'EndlessDepths/Install/Backups/' + [guid]::NewGuid().ToString('N') + '.bin'
                Copy-Item -LiteralPath $target -Destination (Get-EDPath $Root $backup)
            }
            $rollback += [pscustomobject]@{Path=$op.Path;Backup=$backup;Hash=$hash}
            $previous = @($next | Where-Object Path -eq $op.Path)
            if ($previous.Count) { $previous[0].InstalledHash=$op.Hash }
            else { $next += [pscustomobject]@{Path=$op.Path;InstalledHash=$op.Hash;Backup=$backup;BackupHash=$hash;Preserve=$op.Preserve} }
        }
        foreach ($op in $plan) {
            $target = Get-EDPath $Root $op.Path
            [IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($target)) | Out-Null
            if ($op.Hash) { Copy-Item -LiteralPath $op.Source -Destination $target -Force }
            elseif (Test-Path -LiteralPath $target -PathType Leaf) { Remove-Item -LiteralPath $target -Force }
            if ((Get-EDHash $target) -ne $op.Hash) { throw "Copy verification failed: $($op.Path)" }
        }
        if ($sharedLoader) {
            if ((Get-EDHash (Get-EDPath $Root 'dinput8.dll')) -ne $sharedHash) { throw 'Shared loader changed during upgrade.' }
            # Another Mod now owns the proxy and its chain. Keep original backup
            # records, but uninstall must leave both live files in place.
            foreach ($entry in $next) {
                if ($entry.Path -in @('dinput8.dll','dinput8.endless-original.dll')) { $entry.Preserve = $true }
            }
        }
        Set-EDJson (Get-EDPath $Root 'EndlessDepths/Install/state.json') ([pscustomobject]@{Schema=1;Root=$Root;Version=$manifest.Version;Files=@($next)})
    } catch {
        $originalError = $_
        $restoreErrors = @()
        for ($i = $rollback.Count - 1; $i -ge 0; $i--) {
            $item = $rollback[$i]
            try {
                $target = Get-EDPath $Root $item.Path
                # A failed write often leaves the locked file unchanged. Do not
                # let that file prevent restoration of other completed writes.
                if ((Get-EDHash $target) -eq $item.Hash) { continue }
                if ($item.Backup) { Copy-Item -LiteralPath (Get-EDPath $Root $item.Backup) -Destination $target -Force }
                elseif (Test-Path -LiteralPath $target -PathType Leaf) { Remove-Item -LiteralPath $target -Force }
                if ((Get-EDHash $target) -ne $item.Hash) { throw 'Restoration checksum mismatch.' }
            } catch { $restoreErrors += $item.Path + ': ' + $_.Exception.Message }
        }
        if ($restoreErrors.Count) {
            throw ($originalError.Exception.Message + "`nSome files could not be restored; backups are in " + $backupFolder + "`n" + ($restoreErrors -join "`n"))
        }
        throw $originalError
    }
    # Keep original uninstall backups. Intermediate copies created by this
    # successful transaction are no longer needed once state.json commits.
    foreach ($item in $rollback) {
        if (-not $item.Backup -or @($next | Where-Object Backup -eq $item.Backup).Count) { continue }
        try {
            $backupPath = Get-EDPath $Root $item.Backup
            if ((Get-EDHash $backupPath) -eq $item.Hash) { Remove-Item -LiteralPath $backupPath -Force }
        } catch { Write-Warning ('Upgrade succeeded; intermediate backup retained: ' + $item.Backup) }
    }
    $removedReleases = Remove-EDSupersededReleases $Root $Package $manifest
    return [pscustomobject]@{Status='Installed';Version=$manifest.Version;Written=$plan.Count;RemovedPreviousPackageFiles=$removedReleases;Root=$Root}
}
function Repair-EndlessDepths([string]$Root,[string]$Package) {
    $Root = [IO.Path]::GetFullPath($Root).TrimEnd('\')
    $manifest = Get-Content -LiteralPath (Get-EDPath $Package 'package.json') -Raw -Encoding UTF8 | ConvertFrom-Json
    if ((Get-EDHash (Get-EDPath $Root 'nioh2.exe')) -ne $manifest.GameSha256) { throw 'Unsupported nioh2.exe. This package requires Steam Nioh 2 1.28.08.' }
    $old = Read-EDState $Root
    if (-not $old) { throw 'No old installation state. Use normal installation; retain all files if the Install folder was deleted.' }
    if (Test-EDSharedLoader (Get-EDHash (Get-EDPath $Root 'dinput8.dll'))) { return Install-EndlessDepths $Root $Package }
    $record = @($old.Files | Where-Object Path -eq 'dinput8.dll')
    if ($record.Count -ne 1) { throw 'Old state must contain exactly one managed dinput8.dll; nothing changed.' }
    $loader = @($manifest.Files | Where-Object Path -eq 'dinput8.dll')
    if ($loader.Count -ne 1) { throw 'Package must contain exactly one dinput8.dll.' }
    # Preflight every payload and every other upgrade target before any repair.
    $seen = @{}
    foreach ($asset in $manifest.Files) {
        Assert-EDOwned $asset.Path
        if ($seen.ContainsKey($asset.Path)) { throw 'Duplicate payload path.' }; $seen[$asset.Path]=$true
        if ((Get-EDHash (Get-EDPath $Package ('Payload/' + $asset.Path))) -ne $asset.Sha256) { throw "Package checksum mismatch: $($asset.Path)" }
        $target = Get-EDPath $Root $asset.Path
        if (Test-Path -LiteralPath $target -PathType Container) { throw "A directory occupies the required file path: $($asset.Path)" }
        if ($asset.Path -eq 'dinput8.dll' -or ($asset.Preserve -and (Test-Path -LiteralPath $target))) { continue }
        $prior = @($old.Files | Where-Object Path -eq $asset.Path)
        if ($prior.Count -gt 1) { throw 'Duplicate installation record.' }
        if ($prior.Count -and (Get-EDHash $target) -ne $prior[0].InstalledHash) { throw "Another managed file also changed; loader repair changed nothing: $($asset.Path)" }
    }
    foreach ($entry in $old.Files) {
        if ($entry.Preserve -or $entry.Path -eq 'dinput8.dll') { continue }
        if ((Get-EDHash (Get-EDPath $Root $entry.Path)) -ne $entry.InstalledHash) { throw "Another managed file also changed; loader repair changed nothing: $($entry.Path)" }
    }
    $target = Get-EDPath $Root 'dinput8.dll'
    $currentHash = Get-EDHash $target
    if ($currentHash -eq $record[0].InstalledHash) { return Install-EndlessDepths $Root $Package }
    $relative = 'EndlessDepths/Install/RepairBackups/' + [guid]::NewGuid().ToString('N')
    $folder = Get-EDPath $Root $relative
    [IO.Directory]::CreateDirectory($folder) | Out-Null
    $statePath = Get-EDPath $Root 'EndlessDepths/Install/state.json'
    $stateBackup = Get-EDPath $Root ($relative + '/state.before.json')
    $stateHash = Get-EDHash $statePath
    Copy-Item -LiteralPath $statePath -Destination $stateBackup
    if ((Get-EDHash $stateBackup) -ne $stateHash) { throw 'State backup verification failed; repair stopped.' }
    $dllBackup = $null
    if ($currentHash) {
        $dllBackup = Get-EDPath $Root ($relative + '/dinput8.before.dll')
        Copy-Item -LiteralPath $target -Destination $dllBackup
        if ((Get-EDHash $dllBackup) -ne $currentHash) { throw 'Current dinput8.dll backup verification failed; repair stopped.' }
    }
    $report = [pscustomobject]@{Root=$Root;OldVersion=$old.Version;TargetVersion=$manifest.Version;BeforeHash=$currentHash;Backup=$dllBackup;StateBackup=$stateBackup;ReplacementHash=$loader[0].Sha256;Status='Prepared'}
    $reportPath = Get-EDPath $Root ($relative + '/repair.json')
    Set-EDJson $reportPath $report
    try {
        Copy-Item -LiteralPath (Get-EDPath $Package 'Payload/dinput8.dll') -Destination $target -Force
        if ((Get-EDHash $target) -ne $loader[0].Sha256) { throw 'Repaired loader checksum mismatch.' }
        $record[0].InstalledHash = $loader[0].Sha256
        # Preserve every original Backup/BackupHash for genuine uninstallation.
        Set-EDJson $statePath $old
        $result = Install-EndlessDepths $Root $Package
    } catch {
        $failure = $_
        $rollbackErrors = @()
        try {
            if ((Get-EDHash $target) -ne $currentHash) {
                if ($dllBackup) {
                    if ((Get-EDHash $dllBackup) -ne $currentHash) { throw 'Repair backup checksum mismatch.' }
                    Copy-Item -LiteralPath $dllBackup -Destination $target -Force
                } elseif (Test-Path -LiteralPath $target -PathType Leaf) {
                    if ((Get-EDHash $target) -ne $loader[0].Sha256) { throw 'Loader changed again; retained instead of deleting it.' }
                    Remove-Item -LiteralPath $target -Force
                }
            }
            if ((Get-EDHash $target) -ne $currentHash) { throw 'Loader rollback checksum mismatch.' }
        } catch { $rollbackErrors += $_.Exception.Message }
        try {
            if ((Get-EDHash $stateBackup) -ne $stateHash) { throw 'Repair state backup checksum mismatch.' }
            Copy-Item -LiteralPath $stateBackup -Destination $statePath -Force
            if ((Get-EDHash $statePath) -ne $stateHash) { throw 'State rollback checksum mismatch.' }
        } catch { $rollbackErrors += $_.Exception.Message }
        if ($rollbackErrors.Count) { throw ($failure.Exception.Message + "`nRepair backup: " + $folder + "`n" + ($rollbackErrors -join "`n")) }
        throw $failure
    }
    $report.Status = 'RepairedAndInstalled'
    try { Set-EDJson $reportPath $report } catch { Write-Warning ('Installation succeeded; could not update repair report: ' + $reportPath) }
    return [pscustomobject]@{Status='RepairedAndInstalled';Version=$result.Version;Root=$Root;RecoveryBackup=$folder;LoaderWasMissing=(-not $currentHash)}
}
function Uninstall-EndlessDepths([string]$Root) {
    $state = Read-EDState $Root
    if (-not $state) { throw 'No installation made by this installer was found.' }
    $conflicts = @()
    foreach ($entry in $state.Files) {
        if ($entry.Preserve) { continue }
        if ((Get-EDHash (Get-EDPath $Root $entry.Path)) -ne $entry.InstalledHash) { $conflicts += $entry.Path }
    }
    # Refuse before touching anything if another mod/user changed a managed file.
    if ($conflicts.Count) { throw ('Files changed after installation; nothing removed: ' + ($conflicts -join ', ')) }
    foreach ($entry in $state.Files) {
        if ($entry.Preserve) { continue }
        $target = Get-EDPath $Root $entry.Path
        if ($entry.Backup) { Copy-Item -LiteralPath (Get-EDPath $Root $entry.Backup) -Destination $target -Force }
        elseif (Test-Path -LiteralPath $target -PathType Leaf) { Remove-Item -LiteralPath $target -Force }
    }
    $statePath = Get-EDPath $Root 'EndlessDepths/Install/state.json'
    $archive = Get-EDPath $Root ('EndlessDepths/Install/uninstalled-' + [guid]::NewGuid().ToString('N') + '.json')
    Move-Item -LiteralPath $statePath -Destination $archive
    return [pscustomobject]@{Status='Uninstalled';SettingsPreserved=$true;Root=$Root}
}
Export-ModuleMember -Function Install-EndlessDepths,Repair-EndlessDepths,Uninstall-EndlessDepths,Get-EDPath,Get-EDHash
