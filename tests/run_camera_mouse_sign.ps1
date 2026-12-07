$ErrorActionPreference='Stop'
Set-Location (Split-Path $PSScriptRoot -Parent)
& "$env:USERPROFILE/.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe" tools/prepare_camera_mouse_sign_test.py
if($LASTEXITCODE){throw 'Camera mouse sign preparation failed'}
$vs=& "${env:ProgramFiles(x86)}/Microsoft Visual Studio/Installer/vswhere.exe" -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
$lines=& $env:ComSpec /d /c "call `"$vs\Common7\Tools\VsDevCmd.bat`" -arch=amd64 -host_arch=amd64 >nul && set"
if($LASTEXITCODE){throw 'Visual Studio setup failed'}
foreach($line in $lines){if($line -match '^([^=]+)=(.*)$'){[Environment]::SetEnvironmentVariable($Matches[1],$Matches[2],'Process')}}
$imgui='out/build/release/_deps/imgui-src'
$toml='out/build/release/_deps/tomlplusplus-src/include'
& "$vs/VC/Tools/Llvm/x64/bin/clang++.exe" -std=c++20 -O1 -DUNICODE -D_UNICODE -D_CRT_SECURE_NO_WARNINGS -Isrc -Isdk/runtime -Igenerated/game "-I$imgui" "-I$toml" tests/camera_mouse_sign_test.cpp "$imgui/imgui.cpp" "$imgui/imgui_draw.cpp" "$imgui/imgui_tables.cpp" "$imgui/imgui_widgets.cpp" -luser32 -o analysis/camera_mouse_sign_test.exe
if($LASTEXITCODE){throw 'Camera mouse sign compilation failed'}
& ./analysis/camera_mouse_sign_test.exe
if($LASTEXITCODE){throw 'Camera mouse sign fixture failed'}
$global:LASTEXITCODE=0
