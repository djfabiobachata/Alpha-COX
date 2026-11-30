# Builds the .exe installer (Inno Setup) and the .zip for Windows.
param(
    [Parameter(Mandatory = $true)][string]$Art,
    [Parameter(Mandatory = $true)][string]$Version,
    [Parameter(Mandatory = $true)][string]$Out
)
$ErrorActionPreference = "Stop"

New-Item -ItemType Directory -Force -Path $Out | Out-Null
$ArtFull = (Resolve-Path $Art).Path
$OutFull = (Resolve-Path $Out).Path

# Inno Setup: preinstalled on GitHub runners, otherwise install via Chocolatey
$iscc = "${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe"
if (-not (Test-Path $iscc)) {
    choco install innosetup -y --no-progress | Out-Host
}
if (-not (Test-Path $iscc)) { throw "ISCC.exe not found" }

& $iscc "/DMyAppVersion=$Version" "/DArtDir=$ArtFull" "/DOutDir=$OutFull" "installer\windows\AlphaCOX.iss"
if ($LASTEXITCODE -ne 0) { throw "Inno Setup returned $LASTEXITCODE" }

# Zip archive for manual installation
$zipDir = Join-Path $env:RUNNER_TEMP "Alpha-COX-$Version-Windows"
New-Item -ItemType Directory -Force -Path $zipDir | Out-Null
Copy-Item -Recurse -Force (Join-Path $ArtFull "VST3\Alpha COX.vst3") $zipDir
Copy-Item -Force (Join-Path $ArtFull "Standalone\Alpha COX.exe") $zipDir
@"
Alpha COX $Version - manual installation on Windows

1. Copy the "Alpha COX.vst3" folder to  C:\Program Files\Common Files\VST3\
2. (Optional) "Alpha COX.exe" is the Standalone version and runs from any folder.
3. Restart your DAW and rescan plugins
   (FL Studio: Options > Manage plugins > Find more plugins).

Easier: use the Setup.exe installer, it installs everything automatically.
"@ | Set-Content -Encoding UTF8 (Join-Path $zipDir "README.txt")

Compress-Archive -Path $zipDir -DestinationPath (Join-Path $OutFull "Alpha-COX-$Version-Windows.zip") -Force
Get-ChildItem $OutFull
