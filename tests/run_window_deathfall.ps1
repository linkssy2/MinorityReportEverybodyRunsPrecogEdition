$ErrorActionPreference = 'Stop'
Set-Location (Split-Path $PSScriptRoot -Parent)
& "$env:USERPROFILE/.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe" tools/prepare_window_deathfall_test.py
if ($LASTEXITCODE) { throw 'Window fixture preparation failed.' }
$vs = & "${env:ProgramFiles(x86)}/Microsoft Visual Studio/Installer/vswhere.exe" -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
$lines = & $env:ComSpec /d /c "call `"$vs\Common7\Tools\VsDevCmd.bat`" -arch=amd64 -host_arch=amd64 >nul && set"
if ($LASTEXITCODE) { throw 'Visual Studio setup failed.' }
foreach ($line in $lines) { if ($line -match '^([^=]+)=(.*)$') { [Environment]::SetEnvironmentVariable($Matches[1], $Matches[2], 'Process') } }
& "$vs/VC/Tools/Llvm/x64/bin/clang++.exe" -std=c++20 -O2 -DNDEBUG -Isdk/runtime tests/window_deathfall_test.cpp -o analysis/window_deathfall_test.exe
if ($LASTEXITCODE) { throw 'Window fixture compilation failed.' }
& ./analysis/window_deathfall_test.exe
if ($LASTEXITCODE) { throw 'Window fixture failed.' }
$negative = & ./analysis/window_deathfall_test.exe --omit-hook 2>&1
if ($LASTEXITCODE -ne 90 -or "$negative" -notmatch '!queued') { throw "Omitted-hook negative failed: $negative" }
Write-Output "PASS omitted window hook exposes immediate native deletion: $negative"
$global:LASTEXITCODE = 0
