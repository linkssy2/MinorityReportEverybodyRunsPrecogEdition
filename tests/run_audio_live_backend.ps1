$ErrorActionPreference = 'Stop'
Set-Location (Split-Path $PSScriptRoot -Parent)
$vs = & "${env:ProgramFiles(x86)}/Microsoft Visual Studio/Installer/vswhere.exe" -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vs) { throw 'Visual Studio C++ tools missing.' }
$lines = & $env:ComSpec /d /c "call `"$vs\Common7\Tools\VsDevCmd.bat`" -arch=amd64 -host_arch=amd64 >nul && set"
if ($LASTEXITCODE) { throw 'Visual Studio setup failed.' }
foreach ($line in $lines) { if ($line -match '^([^=]+)=(.*)$') { [Environment]::SetEnvironmentVariable($Matches[1], $Matches[2], 'Process') } }
& "$vs/VC/Tools/Llvm/x64/bin/clang++.exe" -std=c++20 -O2 -Isdk/runtime tests/audio_live_backend_test.cpp sdk/runtime/audio/xaudio2.cpp -lole32 -lxaudio2 -o analysis/audio_live_backend_test.exe
if ($LASTEXITCODE) { throw 'Audio backend test compilation failed.' }
& ./analysis/audio_live_backend_test.exe
if ($LASTEXITCODE) { throw 'Live backend switch failed; this hardware check requires a 7.1-capable Windows device.' }
