param([string]$BuildDirectory = 'out/build/windows', [switch]$LauncherOnly, [switch]$Diagnostics)
$ErrorActionPreference = 'Stop'
Set-Location (Split-Path $PSScriptRoot -Parent)
if ($LauncherOnly) { & "$PSScriptRoot/build-launcher.ps1" -BuildDirectory $BuildDirectory; return }
& "$PSScriptRoot/prepare-menu-skin.ps1"
$posePython = "$env:USERPROFILE/.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe"
& $posePython tools/prepare_clean_menu_font.py
if ($LASTEXITCODE) { throw 'Clean menu font preparation failed.' }
& $posePython tools/prepare_precog_title.py
if ($LASTEXITCODE) { throw 'Precog title preparation failed.' }
& $posePython tools/prepare_unarmed_locomotion.py
if ($LASTEXITCODE) { throw 'Private unarmed locomotion preparation failed.' }
& $posePython tools/prepare_reload_pose.py
if ($LASTEXITCODE) { throw 'Private reload pose preparation failed.' }
& $posePython tools/prepare_turn_pose.py
if ($LASTEXITCODE) { throw 'Private turning pose preparation failed.' }
& $posePython tools/prepare_nicki_pose.py
if ($LASTEXITCODE) { throw 'Private Nicki pose preparation failed.' }
& $posePython tools/prepare_crouch_pose.py
if ($LASTEXITCODE) { throw 'Private crouch pose preparation failed.' }
$vs = & "${env:ProgramFiles(x86)}/Microsoft Visual Studio/Installer/vswhere.exe" -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vs) { throw 'Visual Studio C++ tools missing.' }
$lines = & $env:ComSpec /d /c "call `"$vs\Common7\Tools\VsDevCmd.bat`" -arch=amd64 -host_arch=amd64 >nul && set"
if ($LASTEXITCODE) { throw 'Visual Studio setup failed.' }
foreach ($line in $lines) { if ($line -match '^([^=]+)=(.*)$') { [Environment]::SetEnvironmentVariable($Matches[1], $Matches[2], 'Process') } }
$clang = "$vs/VC/Tools/Llvm/x64/bin"
if (!(Test-Path "$clang/lld-link.exe")) { throw 'Visual Studio LLVM linker missing.' }
$env:Path = "$clang;$env:Path"
$env:GIT_CONFIG_COUNT='1'
$env:GIT_CONFIG_KEY_0='http.sslBackend'
$env:GIT_CONFIG_VALUE_0='openssl'
& $posePython tools/prepare_hd_menus.py "$clang/clang++.exe" "$BuildDirectory/textures/replacement/menus"
if ($LASTEXITCODE) { throw 'Private HD menu preparation failed.' }
$quiet = if ($Diagnostics) { 'OFF' } else { 'ON' }
cmake -S . -B $BuildDirectory -G Ninja "-DXBE_QUIET_RELEASE=$quiet" -DCMAKE_BUILD_TYPE=RelWithDebInfo -DCMAKE_C_FLAGS=-march=x86-64-v2 -DCMAKE_CXX_FLAGS=-march=x86-64-v2 "-DCMAKE_C_COMPILER=$clang/clang.exe" "-DCMAKE_CXX_COMPILER=$clang/clang++.exe" "-DFETCHCONTENT_BASE_DIR=$PWD/out/build/release/_deps"
if ($LASTEXITCODE) { throw 'Configure failed.' }
cmake --build $BuildDirectory -j 8
if ($LASTEXITCODE) { throw 'Build failed.' }
& "$PSScriptRoot/build-launcher.ps1" -BuildDirectory $BuildDirectory

