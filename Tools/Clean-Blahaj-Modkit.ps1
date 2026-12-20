# Clean-Blahaj-Modkit.ps1
# Removes leftover Blahaj files from the PD3 modkit and tidies the Backups folder.
# Shows everything first and asks before deleting. Nothing the mod needs is touched.
#
# Run (from the folder this script is in):
#   powershell -NoProfile -ExecutionPolicy Bypass -File .\Clean-Blahaj-Modkit.ps1

param([string]$Modkit = 'T:\PD3-Modkit-main')

$ErrorActionPreference = 'Stop'
if (-not (Test-Path -LiteralPath (Join-Path $Modkit 'PAYDAY3.uproject'))) { throw "No modkit found at $Modkit" }

if (Get-Process -Name 'UnrealEditor', 'UnrealEditor-Cmd' -ErrorAction SilentlyContinue) {
    Write-Host 'Close the Unreal editor first (and end any UnrealEditor processes in Task Manager).' -ForegroundColor Yellow
    exit 1
}

$saved = Join-Path $Modkit 'Saved'
$backups = Join-Path $Modkit 'Backups'
$delete = New-Object System.Collections.Generic.List[object]

function Add-Item([string]$Path, [string]$Why) {
    if (Test-Path -LiteralPath $Path) { $delete.Add([pscustomobject]@{ Path = $Path; Why = $Why }) }
}

# 1. Temp files left by the failed saves (Error Code 32).
Get-ChildItem -LiteralPath $saved -File -Filter '*Blahaj*.tmp' -ErrorAction SilentlyContinue |
    ForEach-Object { Add-Item $_.FullName 'temp file from a failed save' }

# 2. Autosaves. All of them are old copies of Blahaj assets (including ones already deleted).
Add-Item (Join-Path $saved 'Autosaves') 'old autosaves of Blahaj assets'

# 3. Old cook / packaging output. CrimeFactory makes it again when you package.
Add-Item (Join-Path $saved 'Cooked') 'old cook output'
Add-Item (Join-Path $saved 'StagedBuilds') 'old packaging output'
Add-Item (Join-Path $Modkit 'Mods\Blahaj\Saved') 'old cook output'

# 4. CrimeFactory results from when the mod was still called "Blaha".
Get-ChildItem -LiteralPath (Join-Path $saved 'CrimeFactory\Results') -File -Filter 'Blaha_*' -ErrorAction SilentlyContinue |
    ForEach-Object { Add-Item $_.FullName 'results for the old "Blaha" name' }

# 5. Crash reports and editor temp files.
Add-Item (Join-Path $saved 'Crashes') 'old crash reports'
Add-Item (Join-Path $saved 'Temp') 'editor temp files'

# 6. Old update backups. Keep only the newest one.
$old = Get-ChildItem -LiteralPath $backups -Directory -Filter 'Blahaj-*' -ErrorAction SilentlyContinue |
    Sort-Object Name -Descending | Select-Object -Skip 1
foreach ($dir in $old) { Add-Item $dir.FullName 'older update backup (newest one is kept)' }

# Loose original bag files in Backups get moved into their own folder (not deleted).
$loose = @(Get-ChildItem -LiteralPath $backups -File -ErrorAction SilentlyContinue |
    Where-Object { $_.Name -like '*MoneyBag*' })
$originals = Join-Path $backups 'Original-MoneyBag'

if ($delete.Count -eq 0 -and $loose.Count -eq 0) {
    Write-Host 'Nothing to clean. The modkit is already tidy.' -ForegroundColor Green
    exit 0
}

function Get-Size([string]$Path) {
    $item = Get-Item -LiteralPath $Path
    if ($item.PSIsContainer) {
        return (Get-ChildItem -LiteralPath $Path -Recurse -File -Force -ErrorAction SilentlyContinue |
            Measure-Object -Property Length -Sum).Sum
    }
    return $item.Length
}

$total = 0
Write-Host ''
Write-Host 'Will DELETE:' -ForegroundColor Cyan
foreach ($entry in $delete) {
    $size = [long](Get-Size $entry.Path)
    $total += $size
    Write-Host ('  {0,9:N1} MB  {1}' -f ($size / 1MB), $entry.Path.Substring($Modkit.Length + 1))
    Write-Host ('               ({0})' -f $entry.Why) -ForegroundColor DarkGray
}
if ($loose.Count) {
    Write-Host ''
    Write-Host 'Will MOVE into Backups\Original-MoneyBag:' -ForegroundColor Cyan
    foreach ($file in $loose) { Write-Host "  $($file.Name)" }
}
Write-Host ''
Write-Host ('Frees about {0:N1} MB.' -f ($total / 1MB))
Write-Host 'Not touched: Mods\Blahaj, Content, AssetRegistry.bin, the newest backup, and all modkit files.'
Write-Host ''
if ((Read-Host 'Go ahead? (y/n)') -notmatch '^[yY]') { Write-Host 'Cancelled. Nothing changed.'; exit 0 }

foreach ($entry in $delete) {
    Remove-Item -LiteralPath $entry.Path -Recurse -Force
    Write-Host "Deleted  $($entry.Path.Substring($Modkit.Length + 1))"
}
if ($loose.Count) {
    New-Item -ItemType Directory -Path $originals -Force | Out-Null
    foreach ($file in $loose) {
        Move-Item -LiteralPath $file.FullName -Destination $originals -Force
        Write-Host "Moved    Backups\$($file.Name) -> Backups\Original-MoneyBag"
    }
}
Write-Host ''
Write-Host 'Done.' -ForegroundColor Green
