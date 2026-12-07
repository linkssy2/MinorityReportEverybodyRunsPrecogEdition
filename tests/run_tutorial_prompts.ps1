$ErrorActionPreference = 'Stop'
Set-Location (Split-Path $PSScriptRoot -Parent)
$python = "$env:USERPROFILE/.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe"
& $python tools/prepare_tutorial_prompts_test.py
if ($LASTEXITCODE) { throw 'Prompt fixture preparation failed.' }
$vs = & "${env:ProgramFiles(x86)}/Microsoft Visual Studio/Installer/vswhere.exe" -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vs) { throw 'Visual Studio C++ tools missing.' }
$lines = & $env:ComSpec /d /c "call `"$vs\Common7\Tools\VsDevCmd.bat`" -arch=amd64 -host_arch=amd64 >nul && set"
if ($LASTEXITCODE) { throw 'Visual Studio setup failed.' }
foreach ($line in $lines) { if ($line -match '^([^=]+)=(.*)$') { [Environment]::SetEnvironmentVariable($Matches[1], $Matches[2], 'Process') } }
& "$vs/VC/Tools/Llvm/x64/bin/clang++.exe" -std=c++20 -O2 -DNDEBUG -D_CRT_SECURE_NO_WARNINGS -Isdk/runtime -Isrc -Igenerated/game tests/tutorial_prompts_test.cpp -o analysis/tutorial_prompts_test.exe
if ($LASTEXITCODE) { throw 'Prompt fixture compilation failed.' }
& ./analysis/tutorial_prompts_test.exe
if ($LASTEXITCODE) { throw 'Prompt fixture failed.' }


