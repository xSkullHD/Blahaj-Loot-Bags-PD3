[CmdletBinding()]
param(
    [string]$Project = 'T:\PD3-Modkit-main\PAYDAY3.uproject',
    # Leave empty to find the UE5-PD3 editor from the project's engine association.
    [string]$Editor = '',
    [string]$Version = '1.5.0'
)

$ErrorActionPreference = 'Stop'

function Resolve-Editor([string]$ProjectFile) {
    $project = Get-Content -LiteralPath $ProjectFile -Raw | ConvertFrom-Json
    $assoc = [string]$project.EngineAssociation
    $candidates = @()
    if ($assoc) {
        $root = Get-ItemPropertyValue -LiteralPath 'HKCU:\Software\Epic Games\Unreal Engine\Builds' -Name $assoc -ErrorAction SilentlyContinue
        if ($root) { $candidates += (Join-Path $root 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe') }
    }
    $candidates += 'T:\PD3 UE5\UE5_PD3\Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
    foreach ($c in $candidates) { if (Test-Path -LiteralPath $c -PathType Leaf) { return $c } }
    throw 'Could not find UnrealEditor-Cmd.exe for the UE5-PD3 editor. Pass -Editor "<engine>\Engine\Binaries\Win64\UnrealEditor-Cmd.exe".'
}

if (Get-Process -Name UnrealEditor, UnrealEditor-Cmd -ErrorAction SilentlyContinue) {
    throw 'Close Unreal Editor and wait for it to finish shutting down, then run this again.'
}

$Project = (Get-Item -LiteralPath $Project).FullName
if (-not $Editor) { $Editor = Resolve-Editor $Project }
$Editor = (Get-Item -LiteralPath $Editor).FullName
$root = Split-Path -Parent $Project
$engine = (Get-Item -LiteralPath (Join-Path (Split-Path -Parent $Editor) '..\..')).FullName
$dotnet = Get-ChildItem -LiteralPath (Join-Path $engine 'Binaries\ThirdParty\DotNet') -Recurse -Filter dotnet.exe -ErrorAction SilentlyContinue |
    Where-Object { $_.FullName -match 'win-x64' } | Select-Object -First 1 -ExpandProperty FullName
$ubt = Join-Path $engine 'Binaries\DotNET\UnrealBuildTool\UnrealBuildTool.dll'
$engineManifest = Join-Path (Split-Path -Parent $Editor) 'UnrealEditor.modules'
$sourcePlugin = Join-Path $PSScriptRoot 'BlahajAuthoring'
$script = Join-Path $PSScriptRoot 'apply_simple.py'
$modDir = Join-Path $root 'Mods\Blahaj'
$modContent = Join-Path $modDir 'Content'
$pluginFile = Join-Path $modDir 'Blahaj.uplugin'
$leftover = Join-Path $root 'Content\Mods\Blahaj'
foreach ($required in @($ubt, $engineManifest, $script, $pluginFile, (Join-Path $sourcePlugin 'BlahajAuthoring.uplugin'),
        (Join-Path $PSScriptRoot 'bag_appearance.json'))) {
    if (-not (Test-Path -LiteralPath $required -PathType Leaf)) { throw "Missing $required" }
}
if (-not $dotnet) { throw "Could not find the engine's bundled dotnet.exe under $engine\Binaries\ThirdParty\DotNet." }

# Backup
$backup = Join-Path $root ('Backups\Blahaj-customizer-' + (Get-Date -Format 'yyyyMMdd-HHmmss'))
New-Item -ItemType Directory -Path $backup | Out-Null
Copy-Item -LiteralPath $modContent -Destination (Join-Path $backup 'Content') -Recurse
Copy-Item -LiteralPath $pluginFile -Destination $backup
if (Test-Path -LiteralPath $leftover) { Copy-Item -LiteralPath $leftover -Destination (Join-Path $backup 'GameModsBlahaj') -Recurse }
Write-Host "Backup: $backup"

function Restore-Backup {
    Remove-Item -LiteralPath $modContent -Recurse -Force
    Copy-Item -LiteralPath (Join-Path $backup 'Content') -Destination $modContent -Recurse
    Copy-Item -LiteralPath (Join-Path $backup 'Blahaj.uplugin') -Destination $pluginFile -Force
    $savedLeftover = Join-Path $backup 'GameModsBlahaj'
    if (Test-Path -LiteralPath $savedLeftover) {
        if (Test-Path -LiteralPath $leftover) { Remove-Item -LiteralPath $leftover -Recurse -Force }
        Copy-Item -LiteralPath $savedLeftover -Destination $leftover -Recurse
    }
}

# Build the editor-only authoring plugin in a throwaway host project (nothing here ships).
$hostRoot = Join-Path $backup 'Authoring'
$hostPlugins = Join-Path $hostRoot 'Plugins'
New-Item -ItemType Directory -Path (Join-Path $hostRoot 'Source'), $hostPlugins | Out-Null
Copy-Item -LiteralPath $sourcePlugin -Destination $hostPlugins -Recurse
$built = Join-Path $hostPlugins 'BlahajAuthoring\BlahajAuthoring.uplugin'
$hostProject = Join-Path $hostRoot 'BlahajHost.uproject'
@'
{
  "FileVersion": 3,
  "DisableEnginePluginsByDefault": true,
  "Plugins": [{ "Name": "BlahajAuthoring", "Enabled": true }]
}
'@ | Set-Content -LiteralPath $hostProject -Encoding ASCII
@'
using UnrealBuildTool;

public class BlahajHostEditorTarget : TargetRules
{
    public BlahajHostEditorTarget(TargetInfo target) : base(target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.V5;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_5;
        bBuildAllModules = false;
    }
}
'@ | Set-Content -LiteralPath (Join-Path $hostRoot 'Source\BlahajHostEditor.Target.cs') -Encoding ASCII

$dllName = 'UnrealEditor-BlahajAuthoring.dll'
$moduleDir = Join-Path (Split-Path -Parent $built) 'Binaries\Win64'
$buildLog = Join-Path $backup 'authoring-build.log'
Write-Host 'Compiling the Blahaj authoring tool (first build can take a few minutes)...'
& $dotnet $ubt BlahajHostEditor Win64 Development "-Project=$hostProject" -Module=BlahajAuthoring -NoUBTMakefiles -NoHotReload -Unattended 2>&1 |
    Tee-Object -FilePath $buildLog | Out-Null
if ($LASTEXITCODE -ne 0 -or -not (Test-Path -LiteralPath (Join-Path $moduleDir $dllName))) {
    Write-Host ''
    Select-String -LiteralPath $buildLog -Pattern 'error' | Select-Object -First 15 | ForEach-Object { Write-Host $_.Line -ForegroundColor Red }
    throw "The authoring tool did not compile. Nothing in your project was changed. Full log: $buildLog"
}
$buildId = (Get-Content -LiteralPath $engineManifest -Raw | ConvertFrom-Json).BuildId
@{ BuildId = $buildId; Modules = @{ BlahajAuthoring = $dllName } } | ConvertTo-Json |
    Set-Content -LiteralPath (Join-Path $moduleDir 'UnrealEditor.modules') -Encoding ASCII

# Generate the assets headless.
$status = Join-Path $backup 'status.json'
$log = Join-Path $backup 'editor.log'
$env:BLAHAJ_CUSTOMIZER_STATUS = $status
try {
    Write-Host 'Building the Customizer in Unreal (no window, a few minutes)...'
    $editorArgs = @("`"$Project`"", '-run=pythonscript', "-script=`"$script`"", "-PLUGIN=`"$built`"",
        '-EnablePlugins=BlahajAuthoring,PythonScriptPlugin,EditorScriptingUtilities',
        '-unattended', '-nop4', '-nullrhi', '-nosplash', "-abslog=`"$log`"")
    $run = Start-Process -FilePath $Editor -ArgumentList $editorArgs -WindowStyle Hidden -Wait -PassThru
    if (-not (Test-Path -LiteralPath $status)) { throw "Unreal exited with code $($run.ExitCode) before finishing. See $log" }
    $report = Get-Content -LiteralPath $status -Raw | ConvertFrom-Json
    if (-not $report.success) { throw $report.error }
    if ($run.ExitCode -ne 0 -and -not (Select-String -LiteralPath $log -SimpleMatch 'Python script executed successfully' -Quiet)) {
        throw "Unreal returned exit code $($run.ExitCode). See $log"
    }

    $descriptor = Get-Content -LiteralPath $pluginFile -Encoding UTF8 -Raw | ConvertFrom-Json
    $descriptor.VersionName = $Version
    $descriptor.SemVersion = $Version
    $descriptor.Version = [int]$descriptor.Version + 1
    [IO.File]::WriteAllText($pluginFile, ($descriptor | ConvertTo-Json -Depth 32) + [Environment]::NewLine, [Text.UTF8Encoding]::new($false))
} catch {
    Write-Host ''
    Write-Host 'Something failed. Restoring the backup...' -ForegroundColor Yellow
    Restore-Backup
    Write-Host "Restored. Nothing was changed. Details:" -ForegroundColor Red
    Write-Host $_.Exception.Message
    Write-Host "Editor log: $log"
    exit 1
}

# Old cook output. CrimeFactory makes it again when you package.
$saved = Join-Path $modDir 'Saved'
if (Test-Path -LiteralPath $saved) { Remove-Item -LiteralPath $saved -Recurse -Force; Write-Host 'Removed old cook output (Mods\Blahaj\Saved)' }

Write-Host ''
foreach ($line in $report.log) { Write-Host "  $line" }
Write-Host ''
Write-Host "Done. Blahaj.uplugin is now $Version." -ForegroundColor Green
Write-Host 'Next: open the editor, package Blahaj in CrimeFactory, and set each bag under Settings > Mods > Blahaj in game.'
Write-Host "Backup and logs: $backup"
