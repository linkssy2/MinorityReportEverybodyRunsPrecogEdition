$ErrorActionPreference = 'Stop'
Set-Location (Split-Path $PSScriptRoot -Parent)
$vs = & "${env:ProgramFiles(x86)}/Microsoft Visual Studio/Installer/vswhere.exe" -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vs) { throw 'Visual Studio C++ tools missing.' }
$lines = & $env:ComSpec /d /c "call `"$vs\Common7\Tools\VsDevCmd.bat`" -arch=amd64 -host_arch=amd64 >nul && set"
if ($LASTEXITCODE) { throw 'Visual Studio setup failed.' }
foreach ($line in $lines) { if ($line -match '^([^=]+)=(.*)$') { [Environment]::SetEnvironmentVariable($Matches[1], $Matches[2], 'Process') } }
$compiler = "$vs/VC/Tools/Llvm/x64/bin/clang++.exe"
& "$env:USERPROFILE/.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe" tools/prepare_menu_results_test.py
if ($LASTEXITCODE) { throw 'Original results fixture extraction failed.' }
foreach ($test in @('menu_test', 'menu_pointer_test', 'menu_pointer_panels_test', 'menu_results_native_test')) {
    & $compiler -std=c++20 -O2 -DNDEBUG -Isdk/runtime -Isrc "tests/$test.cpp" -o "analysis/$test.exe"
    if ($LASTEXITCODE) { throw "$test compilation failed." }
    & "./analysis/$test.exe"
    if ($LASTEXITCODE) { throw "$test failed." }
}
$global:LASTEXITCODE = 0
