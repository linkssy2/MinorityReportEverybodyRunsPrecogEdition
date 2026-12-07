$ErrorActionPreference = 'Stop'
Set-Location (Split-Path $PSScriptRoot -Parent)
& "$env:USERPROFILE/.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe" tools/prepare_corpse_grab_test.py
if ($LASTEXITCODE) { throw 'Corpse lifecycle fixture preparation failed.' }
$vs = & "${env:ProgramFiles(x86)}/Microsoft Visual Studio/Installer/vswhere.exe" -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
$lines = & $env:ComSpec /d /c "call `"$vs\Common7\Tools\VsDevCmd.bat`" -arch=amd64 -host_arch=amd64 >nul && set"
if ($LASTEXITCODE) { throw 'Visual Studio setup failed.' }
foreach ($line in $lines) { if ($line -match '^([^=]+)=(.*)$') { [Environment]::SetEnvironmentVariable($Matches[1], $Matches[2], 'Process') } }
& "$vs/VC/Tools/Llvm/x64/bin/clang++.exe" -std=c++20 -O2 -DNDEBUG -Isdk/runtime tests/corpse_grab_test.cpp -o analysis/corpse_grab_test.exe
if ($LASTEXITCODE) { throw 'Corpse lifecycle fixture compilation failed.' }
& ./analysis/corpse_grab_test.exe
if ($LASTEXITCODE) { throw 'Corpse lifecycle fixture failed.' }
$negative = & ./analysis/corpse_grab_test.exe --omit-registration 2>&1
if ($LASTEXITCODE -ne 90 -or "$negative" -notmatch 'CorpseCount\(\)==1') { throw "Missing-registration negative control failed: $negative" }
Write-Output "PASS omitted native re-registration fails the corpse-list witness: $negative"
$global:LASTEXITCODE = 0
