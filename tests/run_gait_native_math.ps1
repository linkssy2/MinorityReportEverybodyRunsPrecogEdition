$ErrorActionPreference='Stop'
Set-Location (Split-Path $PSScriptRoot -Parent)
& "$env:USERPROFILE/.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe" tools/prepare_gait_native_math_test.py
if($LASTEXITCODE){throw 'Gait native math preparation failed'}
$vs=& "${env:ProgramFiles(x86)}/Microsoft Visual Studio/Installer/vswhere.exe" -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if(!$vs){throw 'Visual Studio C++ tools missing'}
$lines=& $env:ComSpec /d /c "call `"$vs\Common7\Tools\VsDevCmd.bat`" -arch=amd64 -host_arch=amd64 >nul && set"
if($LASTEXITCODE){throw 'Visual Studio setup failed'}
foreach($line in $lines){if($line -match '^([^=]+)=(.*)$'){[Environment]::SetEnvironmentVariable($Matches[1],$Matches[2],'Process')}}
& "$vs/VC/Tools/Llvm/x64/bin/clang++.exe" -std=c++20 -O2 -DNDEBUG -Isdk/runtime tests/gait_native_math_test.cpp -o analysis/gait_native_math_test.exe
if($LASTEXITCODE){throw 'Gait native math compilation failed'}
& ./analysis/gait_native_math_test.exe
if($LASTEXITCODE){throw 'Gait native math fixture failed'}
$global:LASTEXITCODE=0
