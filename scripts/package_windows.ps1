# Crea l'installer .exe (Inno Setup) e lo .zip per Windows.
param(
    [Parameter(Mandatory = $true)][string]$Art,
    [Parameter(Mandatory = $true)][string]$Version,
    [Parameter(Mandatory = $true)][string]$Out
)
$ErrorActionPreference = "Stop"

New-Item -ItemType Directory -Force -Path $Out | Out-Null
$ArtFull = (Resolve-Path $Art).Path
$OutFull = (Resolve-Path $Out).Path

# Inno Setup: preinstallato sui runner GitHub, altrimenti via Chocolatey
$iscc = "${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe"
if (-not (Test-Path $iscc)) {
    choco install innosetup -y --no-progress | Out-Host
}
if (-not (Test-Path $iscc)) { throw "ISCC.exe non trovato" }

& $iscc "/DMyAppVersion=$Version" "/DArtDir=$ArtFull" "/DOutDir=$OutFull" "installer\windows\AlphaCOX.iss"
if ($LASTEXITCODE -ne 0) { throw "Inno Setup ha restituito $LASTEXITCODE" }

# Archivio zip per l'installazione manuale
$zipDir = Join-Path $env:RUNNER_TEMP "Alpha-COX-$Version-Windows"
New-Item -ItemType Directory -Force -Path $zipDir | Out-Null
Copy-Item -Recurse -Force (Join-Path $ArtFull "VST3\Alpha COX.vst3") $zipDir
Copy-Item -Force (Join-Path $ArtFull "Standalone\Alpha COX.exe") $zipDir
@"
Alpha COX $Version - installazione manuale su Windows

1. Copia la cartella "Alpha COX.vst3" in  C:\Program Files\Common Files\VST3\
2. (Facoltativo) "Alpha COX.exe" e' la versione Standalone, avviabile da qualsiasi cartella.
3. Riavvia la DAW e fai una nuova scansione dei plugin
   (FL Studio: Options > Manage plugins > Find more plugins).

Piu' semplice: usa il file Setup.exe, installa tutto in automatico.
"@ | Set-Content -Encoding UTF8 (Join-Path $zipDir "LEGGIMI.txt")

Compress-Archive -Path $zipDir -DestinationPath (Join-Path $OutFull "Alpha-COX-$Version-Windows.zip") -Force
Get-ChildItem $OutFull
