$ErrorActionPreference = 'Stop'
Set-Location (Split-Path $PSScriptRoot -Parent)
& "$env:USERPROFILE/.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe" tools/prepare_combat_optional_component_test.py
if ($LASTEXITCODE) { throw 'Combat optional-component preparation failed.' }
$vs = & "${env:ProgramFiles(x86)}/Microsoft Visual Studio/Installer/vswhere.exe" -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
$lines = & $env:ComSpec /d /c "call `"$vs\Common7\Tools\VsDevCmd.bat`" -arch=amd64 -host_arch=amd64 >nul && set"
if ($LASTEXITCODE) { throw 'Visual Studio setup failed.' }
foreach ($line in $lines) { if ($line -match '^([^=]+)=(.*)$') { [Environment]::SetEnvironmentVariable($Matches[1], $Matches[2], 'Process') } }
& "$vs/VC/Tools/Llvm/x64/bin/clang++.exe" -std=c++20 -O2 -DNDEBUG -Isdk/runtime tests/combat_optional_component_test.cpp -o analysis/combat_optional_component_test.exe
if ($LASTEXITCODE) { throw 'Combat optional-component compilation failed.' }
& ./analysis/combat_optional_component_test.exe
if ($LASTEXITCODE) { throw 'Combat optional-component fixture failed.' }
& ./analysis/combat_optional_component_test.exe --omit-hook
if ($LASTEXITCODE) { throw 'Original null-write negative witness failed.' }
$global:LASTEXITCODE = 0
