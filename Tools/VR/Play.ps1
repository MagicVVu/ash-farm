# Launch the Win64 project with stereo requested for this process only.
$ErrorActionPreference = 'Stop'
$root = (Get-Item -LiteralPath $PSScriptRoot).Parent.Parent.FullName
$project = Join-Path $root 'AshFarm.uproject'
$version = (Get-Content -LiteralPath $project -Raw -Encoding UTF8 | ConvertFrom-Json).EngineAssociation
$manifest = Join-Path $env:ProgramData 'Epic\UnrealEngineLauncher\LauncherInstalled.dat'
$engine = Join-Path $env:ProgramFiles "Epic Games\UE_$version"
if (Test-Path -LiteralPath $manifest) {
    $entry = (Get-Content -LiteralPath $manifest -Raw -Encoding UTF8 | ConvertFrom-Json).InstallationList |
        Where-Object AppName -eq "UE_$version" | Select-Object -First 1
    if ($entry) { $engine = $entry.InstallLocation }
}
if ($env:ASHFARM_UE_ROOT) { $engine = $env:ASHFARM_UE_ROOT }
$exe = Join-Path $engine 'Engine\Binaries\Win64\UnrealEditor.exe'
if (!(Test-Path -LiteralPath $exe)) { throw "Set ASHFARM_UE_ROOT to the Unreal Engine $version installation." }

$runtime = $env:XR_RUNTIME_JSON
if (!$runtime) {
    $runtime = (Get-ItemProperty -LiteralPath 'HKLM:\SOFTWARE\Khronos\OpenXR\1' -Name ActiveRuntime -ErrorAction SilentlyContinue).ActiveRuntime
}
if (!$runtime -or !(Test-Path -LiteralPath $runtime)) {
    throw 'No Windows OpenXR runtime found. Open Meta Horizon Link and make it the active OpenXR runtime. For desktop play use the normal launcher.'
}
Write-Host "OpenXR runtime: $runtime"
Write-Host 'Connect Quest Link before launch. If stereo is unavailable the game keeps the desktop controls.'
$arguments = '"{0}" /Game/0_/Maps/Main -game -vr -windowed -ResX=1280 -ResY=720 -NoLiveCoding -NoSplash -noraytracing -ini:Engine:[/Script/Engine.RendererSettings]:r.Shadow.Virtual.Enable=0' -f $project
Start-Process -FilePath $exe -ArgumentList $arguments -WorkingDirectory $root -WindowStyle Normal
