$ErrorActionPreference = 'Stop'
Set-Location (Split-Path $PSScriptRoot -Parent)
& "$PSScriptRoot/run_shoulder_movement.ps1"
if ($LASTEXITCODE) { throw 'Movement fixture failed.' }
$python = "$env:USERPROFILE/.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe"
& $python tools/prepare_shoulder_animation_test.py
if ($LASTEXITCODE) { throw 'Animation fixture preparation failed.' }
$vs = & "${env:ProgramFiles(x86)}/Microsoft Visual Studio/Installer/vswhere.exe" -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
$compiler = "$vs/VC/Tools/Llvm/x64/bin/clang++.exe"
& $compiler -std=c++20 -O2 -DNDEBUG -D_CRT_SECURE_NO_WARNINGS -Isdk/runtime -Isrc -Igenerated/game tests/shoulder_animation_test.cpp -o analysis/shoulder_animation_test.exe
if ($LASTEXITCODE) { throw 'Animation fixture compilation failed.' }
& ./analysis/shoulder_animation_test.exe
if ($LASTEXITCODE) { throw 'Animation fixture failed.' }
& $compiler -std=c++20 -O2 -DNDEBUG -D_CRT_SECURE_NO_WARNINGS -Isdk/runtime -Isrc -Igenerated/game tests/shoulder_playback_test.cpp -o analysis/shoulder_playback_test.exe
if ($LASTEXITCODE) { throw 'Playback fixture compilation failed.' }
& ./analysis/shoulder_playback_test.exe
if ($LASTEXITCODE) { throw 'Playback fixture failed.' }
