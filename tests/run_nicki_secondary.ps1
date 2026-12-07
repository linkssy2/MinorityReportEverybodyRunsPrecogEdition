$ErrorActionPreference = 'Stop'
Set-Location (Split-Path $PSScriptRoot -Parent)
$python = "$env:USERPROFILE/.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe"
& $python tools/prepare_nicki_pose.py
if ($LASTEXITCODE) { throw 'Nicki rig preparation failed.' }
& $python tools/verify_nicki_pose_seams.py
if ($LASTEXITCODE) { throw 'Nicki hook verification failed.' }
$vs = & "${env:ProgramFiles(x86)}/Microsoft Visual Studio/Installer/vswhere.exe" -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vs) { throw 'Visual Studio C++ tools missing.' }
& "$vs/VC/Tools/Llvm/x64/bin/clang++.exe" -std=c++20 -O2 -D_CRT_SECURE_NO_WARNINGS -Isdk/runtime -Isrc tests/nicki_secondary_test.cpp -o analysis/nicki_secondary_test.exe
if ($LASTEXITCODE) { throw 'Nicki secondary fixture compilation failed.' }
& ./analysis/nicki_secondary_test.exe
if ($LASTEXITCODE) { throw 'Nicki secondary fixture failed.' }
