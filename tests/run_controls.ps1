$ErrorActionPreference = 'Stop'
Set-Location (Split-Path $PSScriptRoot -Parent)
$vswhere = "${env:ProgramFiles(x86)}/Microsoft Visual Studio/Installer/vswhere.exe"
$vs = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vs) { throw 'Visual Studio C++ tools missing.' }
$lines = & $env:ComSpec /d /c "call `"$vs\Common7\Tools\VsDevCmd.bat`" -arch=amd64 -host_arch=amd64 >nul && set"
if ($LASTEXITCODE) { throw 'Visual Studio setup failed.' }
foreach ($line in $lines) {
    if ($line -match '^([^=]+)=(.*)$') { [Environment]::SetEnvironmentVariable($Matches[1], $Matches[2], 'Process') }
}
$compiler = "$vs/VC/Tools/Llvm/x64/bin/clang++.exe"
if (!(Test-Path $compiler)) { throw 'Visual Studio LLVM tools missing.' }
$imgui = 'out/build/release/_deps/imgui-src'
$toml = 'out/build/release/_deps/tomlplusplus-src/include'
if (!(Test-Path "$imgui/imgui.cpp") -or !(Test-Path "$toml/toml++/toml.hpp")) { throw 'Configure the project first to obtain its pinned dependencies.' }
New-Item -ItemType Directory -Force analysis | Out-Null
& $compiler -std=c++20 -Isrc -Isdk/runtime tests/pc_controls_test.cpp -o analysis/pc_controls_test.exe
if ($LASTEXITCODE) { throw 'Control state test compilation failed.' }
& ./analysis/pc_controls_test.exe
if ($LASTEXITCODE) { throw 'Control state test failed.' }
& $compiler -std=c++20 -DUNICODE -D_UNICODE -Isrc -Isdk/runtime "-I$imgui" "-I$toml" tests/pc_controls_bridge_test.cpp "$imgui/imgui.cpp" "$imgui/imgui_draw.cpp" "$imgui/imgui_tables.cpp" "$imgui/imgui_widgets.cpp" -luser32 -o analysis/pc_controls_bridge_test.exe
if ($LASTEXITCODE) { throw 'Control bridge test compilation failed.' }
& ./analysis/pc_controls_bridge_test.exe
if ($LASTEXITCODE) { throw 'Control bridge test failed.' }
Write-Output 'PASS: control state and production bridge tests. No game launch or desktop input.'
