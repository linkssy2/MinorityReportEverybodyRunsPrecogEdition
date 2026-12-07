$ErrorActionPreference = 'Stop'
Set-Location (Split-Path $PSScriptRoot -Parent)
$python = "$env:USERPROFILE/.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe"
& $python tools/prepare_shoulder_aim_test.py
if ($LASTEXITCODE) { throw 'Shoulder aim original contract failed.' }
$vs = & "${env:ProgramFiles(x86)}/Microsoft Visual Studio/Installer/vswhere.exe" -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
$lines = & $env:ComSpec /d /c "call `"$vs\Common7\Tools\VsDevCmd.bat`" -arch=amd64 -host_arch=amd64 >nul && set"
if ($LASTEXITCODE) { throw 'Visual Studio setup failed.' }
foreach ($line in $lines) { if ($line -match '^([^=]+)=(.*)$') { [Environment]::SetEnvironmentVariable($Matches[1], $Matches[2], 'Process') } }
& "$vs/VC/Tools/Llvm/x64/bin/clang++.exe" -std=c++20 -O2 -DNDEBUG -Isdk/runtime -Isrc -Igenerated/game tests/shoulder_aim_test.cpp -o analysis/shoulder_aim_test.exe
if ($LASTEXITCODE) { throw 'Shoulder aim fixture compilation failed.' }
$previousTrace=$env:MR_CAMERA_TRACE
try {
    Remove-Item Env:MR_CAMERA_TRACE -ErrorAction SilentlyContinue
    & ./analysis/shoulder_aim_test.exe
    if ($LASTEXITCODE) { throw 'Shoulder aim fixture failed.' }
    $env:MR_CAMERA_TRACE='1'
    & ./analysis/shoulder_aim_test.exe
    if ($LASTEXITCODE) { throw 'Shoulder aim trace fixture failed.' }
} finally { $env:MR_CAMERA_TRACE=$previousTrace }
