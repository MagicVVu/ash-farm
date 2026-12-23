# Build a standalone Development APK. Install only when explicitly requested.
[CmdletBinding()]
param(
    [string] $EngineRoot = $env:ASHFARM_UE_ROOT,
    [switch] $Install
)
$ErrorActionPreference = 'Stop'
$root = (Get-Item -LiteralPath $PSScriptRoot).Parent.Parent.FullName
$project = Join-Path $root 'AshFarm.uproject'
$version = (Get-Content -LiteralPath $project -Raw -Encoding UTF8 | ConvertFrom-Json).EngineAssociation
if (!$EngineRoot) {
    $EngineRoot = (Get-ItemProperty -LiteralPath "HKLM:\SOFTWARE\EpicGames\Unreal Engine\$version" -ErrorAction SilentlyContinue).InstalledDirectory
    if (!$EngineRoot) { $EngineRoot = Join-Path $env:ProgramFiles "Epic Games\UE_$version" }
}
$engine = Join-Path $EngineRoot 'Engine'
$uat = Join-Path $engine 'Build\BatchFiles\RunUAT.bat'
if (!(Test-Path -LiteralPath $uat)) { throw "Pass -EngineRoot with the path to UE $version." }
if (!(Test-Path -LiteralPath "$engine\Binaries\Android\UnrealGame.target")) {
    throw "Install the Android target platform for UE $version in Epic Games Launcher."
}
$output = Join-Path $root 'Saved\Quest'
& $uat BuildCookRun "-project=$project" -installed -nop4 -unattended -utf8output -platform=Android -cookflavor=ASTC `
    -clientconfig=Development -build -cook -map=/Game/0_/Maps/Main -stage -pak -iostore -compressed `
    -package -archive "-archivedirectory=$output"
if ($LASTEXITCODE) { throw "Unreal packaging failed ($LASTEXITCODE)." }
$apks = @(Get-ChildItem -LiteralPath $output -Recurse -File -Filter 'AshFarm*.apk' |
    Where-Object Name -NotMatch 'Shipping|Universal|AFS')
if ($apks.Count -ne 1) { throw "Expected one AshFarm development APK in $output." }
$apk = $apks[0].FullName
Write-Host "Quest package: $apk"
if (!$Install) { return }

$adb = if ($env:ANDROID_HOME) { Join-Path $env:ANDROID_HOME 'platform-tools\adb.exe' } else { 'adb.exe' }
# -d fails if there is more than one USB target. Never uninstall the previous build or clear saves.
$model = & $adb -d shell getprop ro.product.model
if ($LASTEXITCODE -or $model -notin @('Quest 3S','Quest 3')) {
    throw 'Connect one Quest 3S or Quest 3 by USB and allow USB debugging in the headset.'
}
& $adb -d install -r $apk
if ($LASTEXITCODE) { throw 'Quest installation failed.' }
& $adb -d shell pm path com.magicvvu.ashfarm
if ($LASTEXITCODE) { throw 'Quest could not locate the installed package.' }
