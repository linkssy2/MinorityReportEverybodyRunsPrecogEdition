$ErrorActionPreference = 'Stop'
Set-Location (Split-Path $PSScriptRoot -Parent)
& "$env:USERPROFILE/.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe" tools/prepare_robot_ragdoll_test.py
if ($LASTEXITCODE) { throw 'Robot ragdoll fixture preparation failed.' }
$vs = & "${env:ProgramFiles(x86)}/Microsoft Visual Studio/Installer/vswhere.exe" -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
$lines = & $env:ComSpec /d /c "call `"$vs\Common7\Tools\VsDevCmd.bat`" -arch=amd64 -host_arch=amd64 >nul && set"
if ($LASTEXITCODE) { throw 'Visual Studio setup failed.' }
foreach ($line in $lines) { if ($line -match '^([^=]+)=(.*)$') { [Environment]::SetEnvironmentVariable($Matches[1], $Matches[2], 'Process') } }
& "$vs/VC/Tools/Llvm/x64/bin/clang++.exe" -std=c++20 -O2 -DNDEBUG -D_CRT_SECURE_NO_WARNINGS -Isdk/runtime tests/robot_ragdoll_test.cpp src/game/ammo_drops.cpp -o analysis/robot_ragdoll_test.exe
if ($LASTEXITCODE) { throw 'Robot ragdoll fixture compilation failed.' }
& ./analysis/robot_ragdoll_test.exe
if ($LASTEXITCODE) { throw 'Robot ragdoll fixture failed.' }
$negative = & ./analysis/robot_ragdoll_test.exe --omit-activation 2>&1
if ($LASTEXITCODE -ne 90 -or "$negative" -notmatch 'system_allocations==1') { throw "Missing robot activation negative control failed: $negative" }
Write-Output "PASS original missing activation fails the native system witness: $negative"
$global:LASTEXITCODE = 0
