$ErrorActionPreference = 'Stop'
Set-Location (Split-Path $PSScriptRoot -Parent)
$python = "$env:USERPROFILE/.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe"
& $python tools/prepare_camera_test.py
if ($LASTEXITCODE) { throw 'Camera original contract/fixture preparation failed.' }
$vs = & "${env:ProgramFiles(x86)}/Microsoft Visual Studio/Installer/vswhere.exe" -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vs) { throw 'Visual Studio C++ tools missing.' }
$lines = & $env:ComSpec /d /c "call `"$vs\Common7\Tools\VsDevCmd.bat`" -arch=amd64 -host_arch=amd64 >nul && set"
if ($LASTEXITCODE) { throw 'Visual Studio setup failed.' }
foreach ($line in $lines) { if ($line -match '^([^=]+)=(.*)$') { [Environment]::SetEnvironmentVariable($Matches[1], $Matches[2], 'Process') } }
$compiler = "$vs/VC/Tools/Llvm/x64/bin/clang++.exe"
& $compiler -std=c++20 -O2 -DNDEBUG -Isdk/runtime -Isrc -Igenerated/game tests/camera_test.cpp -o analysis/camera_test.exe
if ($LASTEXITCODE) { throw 'Camera fixture compilation failed.' }
$previousTrace = $env:MR_CAMERA_TRACE
try {
    Remove-Item Env:MR_CAMERA_TRACE -ErrorAction SilentlyContinue
    & ./analysis/camera_test.exe
    if ($LASTEXITCODE) { throw 'Camera fixture failed.' }
    $env:MR_CAMERA_TRACE = '1'
    & ./analysis/camera_test.exe
    if ($LASTEXITCODE) { throw 'Camera trace fixture failed.' }
} finally { $env:MR_CAMERA_TRACE = $previousTrace }
& $compiler -std=c++20 -O2 -DNDEBUG -Isdk/runtime -Isrc tests/fov_test.cpp -o analysis/fov_test.exe
if ($LASTEXITCODE) { throw 'FOV fixture compilation failed.' }
& ./analysis/fov_test.exe
if ($LASTEXITCODE) { throw 'FOV fixture failed.' }
Write-Output 'PASS: optimized production shoulder hooks and actual original look-at fixture. No game launch or desktop input.'
