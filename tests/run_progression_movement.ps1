$ErrorActionPreference = 'Stop'
Set-Location (Split-Path $PSScriptRoot -Parent)
$python = "$env:USERPROFILE/.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe"
& $python tools/check_progression_movement_contract.py
if ($LASTEXITCODE) { throw 'AI diagnostic original contract check failed.' }
$vs = & "${env:ProgramFiles(x86)}/Microsoft Visual Studio/Installer/vswhere.exe" -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vs) { throw 'Visual Studio C++ tools missing.' }
$lines = & $env:ComSpec /d /c "call `"$vs\Common7\Tools\VsDevCmd.bat`" -arch=amd64 -host_arch=amd64 >nul && set"
if ($LASTEXITCODE) { throw 'Visual Studio setup failed.' }
foreach ($line in $lines) { if ($line -match '^([^=]+)=(.*)$') { [Environment]::SetEnvironmentVariable($Matches[1], $Matches[2], 'Process') } }
$compiler = "$vs/VC/Tools/Llvm/x64/bin/clang++.exe"
& $compiler -std=c++20 -O2 -DNDEBUG -Isdk/runtime -Isrc tests/progression_movement_test.cpp -o analysis/progression_movement_test.exe
if ($LASTEXITCODE) { throw 'AI diagnostic fixture compilation failed.' }
$env:MR_PROGRESSION_TRACE = '0'
& ./analysis/progression_movement_test.exe
if ($LASTEXITCODE) { throw 'Disabled AI diagnostic fixture failed.' }
$env:MR_PROGRESSION_TRACE = '1'
& ./analysis/progression_movement_test.exe enabled
if ($LASTEXITCODE) { throw 'Enabled AI diagnostic fixture failed.' }
Remove-Item Env:MR_PROGRESSION_TRACE
