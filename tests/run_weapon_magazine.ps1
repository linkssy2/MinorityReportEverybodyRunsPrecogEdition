param([switch]$BaselineInput)
$ErrorActionPreference = 'Stop'
Set-Location (Split-Path $PSScriptRoot -Parent)
$python = "$env:USERPROFILE/.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe"
$prepareArgs = @(); $compilerArgs = @()
if ($BaselineInput) { $prepareArgs += '--baseline-input'; $compilerArgs += '-DRELOAD_BASELINE_BRIDGE' }
& $python tools/prepare_weapon_magazine_test.py @prepareArgs
if ($LASTEXITCODE) { throw 'Magazine original fixture preparation failed.' }
& $python tools/prepare_weapon_hud_test.py
if ($LASTEXITCODE) { throw 'Magazine HUD original fixture preparation failed.' }
$vs = & "${env:ProgramFiles(x86)}/Microsoft Visual Studio/Installer/vswhere.exe" -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
$lines = & $env:ComSpec /d /c "call `"$vs\Common7\Tools\VsDevCmd.bat`" -arch=amd64 -host_arch=amd64 >nul && set"
if ($LASTEXITCODE) { throw 'Visual Studio setup failed.' }
foreach ($line in $lines) { if ($line -match '^([^=]+)=(.*)$') { [Environment]::SetEnvironmentVariable($Matches[1], $Matches[2], 'Process') } }
& "$vs/VC/Tools/Llvm/x64/bin/clang++.exe" -std=c++20 -O2 -DNDEBUG @compilerArgs -Isdk/runtime -Isrc tests/weapon_magazine_test.cpp -o analysis/weapon_magazine_test.exe
if ($LASTEXITCODE) { throw 'Magazine fixture compilation failed.' }
& ./analysis/weapon_magazine_test.exe
if ($LASTEXITCODE) { throw 'Magazine fixture failed.' }
