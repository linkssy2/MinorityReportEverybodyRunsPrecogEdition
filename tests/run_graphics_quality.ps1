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
$env:Path = "$vs/VC/Tools/Llvm/x64/bin;$env:Path"
$python = 'E:/Recompilations/Dark Watch Recompiled/.venv/Scripts/python.exe'
if (!(Test-Path $python)) { $python = 'python' }
New-Item -ItemType Directory -Force analysis | Out-Null
& clang++ -std=c++20 -DNOMINMAX -DWIN32_LEAN_AND_MEAN -Isdk/runtime -Iout/build/release/_deps/imgui-src -Iout/build/release/_deps/tomlplusplus-src/include -fsyntax-only sdk/runtime/gpu/d3d12.cpp
if ($LASTEXITCODE) { throw 'Production D3D12 translation unit does not compile.' }
& clang++ -std=c++20 -O1 -fuse-ld=lld -Isdk/runtime -Iout/build/release/_deps/tomlplusplus-src/include tests/graphics_settings_test.cpp sdk/runtime/app/settings.cpp -luser32 -o analysis/graphics_settings_test.exe
if ($LASTEXITCODE) { throw 'SDK graphics settings fixture compilation failed.' }
$settingsFolder = Join-Path (Get-Location) ('analysis/graphics-settings-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $settingsFolder | Out-Null
Push-Location $settingsFolder
try {
    & ../graphics_settings_test.exe
    if ($LASTEXITCODE) { throw 'SDK graphics settings fixture failed.' }
} finally { Pop-Location }
& $python -m unittest discover -s tests -p 'test_msaa_gpu.py' -v
if ($LASTEXITCODE) { throw 'Actual backend MSAA GPU tests failed.' }
& $python -m unittest discover -s tests -p 'test_anisotropic.py' -v
if ($LASTEXITCODE) { throw 'Actual sampler policy tests failed.' }
