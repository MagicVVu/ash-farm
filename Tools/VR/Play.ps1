# Launch the Win64 project with stereo requested for this process only.
[CmdletBinding(DefaultParameterSetName = 'Play')]
param(
    [Parameter(ParameterSetName = 'Play')] [switch] $SkipBuild,
    [Parameter(ParameterSetName = 'Build')] [switch] $BuildOnly
)
$ErrorActionPreference = 'Stop'
$root = (Get-Item -LiteralPath $PSScriptRoot).Parent.Parent.FullName
$project = Join-Path $root 'AshFarm.uproject'
$version = (Get-Content -LiteralPath $project -Raw -Encoding UTF8 | ConvertFrom-Json).EngineAssociation
$manifest = Join-Path $env:ProgramData 'Epic\UnrealEngineLauncher\LauncherInstalled.dat'
$engine = $env:ASHFARM_UE_ROOT
if (!$engine) {
    # UnrealVersionSelector also registers engines installed outside the launcher.
    $builds = Get-ItemProperty -LiteralPath 'HKCU:\SOFTWARE\Epic Games\Unreal Engine\Builds' -Name $version -ErrorAction SilentlyContinue
    $engine = $builds.$version
}
if (!$engine -and (Test-Path -LiteralPath $manifest)) {
    $entry = (Get-Content -LiteralPath $manifest -Raw -Encoding UTF8 | ConvertFrom-Json).InstallationList |
        Where-Object AppName -eq "UE_$version" | Select-Object -First 1
    if ($entry) { $engine = $entry.InstallLocation }
}
if (!$engine) { $engine = Join-Path $env:ProgramFiles "Epic Games\UE_$version" }
$exe = Join-Path $engine 'Engine\Binaries\Win64\UnrealEditor.exe'
if (!(Test-Path -LiteralPath $exe)) { throw "Set ASHFARM_UE_ROOT to the Unreal Engine $version installation." }

if (!$BuildOnly) {
    $runtime = $env:XR_RUNTIME_JSON
    if (!$runtime) {
        $runtime = (Get-ItemProperty -LiteralPath 'HKLM:\SOFTWARE\Khronos\OpenXR\1' -Name ActiveRuntime -ErrorAction SilentlyContinue).ActiveRuntime
    }
    if (!$runtime -or !(Test-Path -LiteralPath $runtime -PathType Leaf)) {
        Write-Host 'No active Windows OpenXR runtime.' -ForegroundColor Yellow
        Write-Host '1. Install or open Meta Horizon Link on the PC: https://www.meta.com/quest/setup/'
        Write-Host '2. In Settings > General, set it as the active OpenXR runtime.'
        Write-Host '3. In the headset, open Link, select this PC and launch the connection. Then retry.'
        exit 1
    }
    Write-Host "OpenXR runtime: $runtime"
    Write-Host 'Enter Link in the headset before launch. If stereo is unavailable the game keeps the desktop controls.'
}

$localSDK = Join-Path $root 'Saved\LocalBuildSDK'
$previousSDK = $env:UE_SDKS_ROOT
Push-Location -LiteralPath $root
try {
    if (Test-Path -LiteralPath $localSDK -PathType Container) { $env:UE_SDKS_ROOT = $localSDK }
    if (!$SkipBuild) {
        $build = Join-Path $engine 'Engine\Build\BatchFiles\Build.bat'
        if (!(Test-Path -LiteralPath $build)) { throw "Missing build tool at $build" }
        # UnrealBuildTool decides whether the editor module needs recompilation.
        & $build AshFarmEditor Win64 Development "-Project=$project" -WaitMutex -NoHotReloadFromIDE
        if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    }
    if ($BuildOnly) { return }
    if (!(Test-Path -LiteralPath (Join-Path $root 'Binaries\Win64\UnrealEditor-AshFarm.dll'))) {
        throw 'AshFarmEditor is missing. Run the launcher without -SkipBuild.'
    }

    # Keep the mirror window visible and apply VR rendering limits only to this launch.
    $arguments = @(
        ('"{0}"' -f $project)
        '/Game/0_/Maps/Main -game -vr -windowed -ResX=1280 -ResY=720'
        '-ddc=InstalledNoZenLocalFallback -NoAutoReimport -NoP4 -NoLiveCoding -NoSplash'
        '-noraytracing -ini:Engine:[/Script/Engine.RendererSettings]:r.Shadow.Virtual.Enable=0'
        '-ExecCmds="r.MotionBlurQuality 0,r.DepthOfFieldQuality 0,r.Lumen.DiffuseIndirect.Allow 0,r.Lumen.Reflections.Allow 0,r.ShadowQuality 2"'
    ) -join ' '
    Start-Process -FilePath $exe -ArgumentList $arguments -WorkingDirectory $root -WindowStyle Normal
}
finally {
    $env:UE_SDKS_ROOT = $previousSDK
    Pop-Location
}
