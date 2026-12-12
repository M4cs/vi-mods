param([Parameter(Mandatory=$true)][string]$Game)
$ErrorActionPreference='Stop'
$Game=(Resolve-Path -LiteralPath $Game).Path
Push-Location $PSScriptRoot
try {
    $d='..\sixng\target\release\deps'
    $core=(Get-ChildItem "$d\libsixng_core*.rlib" | Sort-Object LastWriteTime -Descending | Select-Object -First 1).FullName
    $serde=(Get-ChildItem "$d\libserde_json*.rlib" | Sort-Object LastWriteTime -Descending | Select-Object -First 1).FullName
    & .\build.cmd studio
    if($LASTEXITCODE){throw 'Studio build failed'}
    rustc --edition=2021 -C opt-level=2 -L "dependency=$d" --extern "sixng_core=$core" --extern "serde_json=$serde" geometry.rs -o geometry.exe
    if($LASTEXITCODE){throw 'Reader build failed'}
    python index_models.py
    if($LASTEXITCODE){throw 'Index failed'}
    & .\geometry.exe "$Game\levels.rpf" ..\selected.json ..\mesh
    if($LASTEXITCODE){throw 'Geometry stage failed'}
    python models.py ..\mesh
    if($LASTEXITCODE){throw 'Rendering failed'}
} finally { Pop-Location }
