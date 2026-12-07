$ErrorActionPreference = 'Stop'
Set-Location (Split-Path $PSScriptRoot -Parent)
$python = "$env:USERPROFILE/.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe"
& $python tools/prepare_shoulder_fire_test.py
if ($LASTEXITCODE) { throw 'Fire original fixture preparation failed.' }
$vs = & "${env:ProgramFiles(x86)}/Microsoft Visual Studio/Installer/vswhere.exe" -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vs) { throw 'Visual Studio C++ tools missing.' }
$lines = & $env:ComSpec /d /c "call `"$vs\Common7\Tools\VsDevCmd.bat`" -arch=amd64 -host_arch=amd64 >nul && set"
if ($LASTEXITCODE) { throw 'Visual Studio setup failed.' }
foreach ($line in $lines) { if ($line -match '^([^=]+)=(.*)$') { [Environment]::SetEnvironmentVariable($Matches[1], $Matches[2], 'Process') } }
& "$vs/VC/Tools/Llvm/x64/bin/clang++.exe" -std=c++20 -O2 -DNDEBUG -Isdk/runtime -Isrc tests/shoulder_fire_test.cpp -o analysis/shoulder_fire_test.exe
if ($LASTEXITCODE) { throw 'Fire fixture compilation failed.' }
& ./analysis/shoulder_fire_test.exe
if ($LASTEXITCODE) { throw 'Fire fixture failed.' }
