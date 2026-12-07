$ErrorActionPreference = 'Stop'
Set-Location (Split-Path $PSScriptRoot -Parent)
& ./scripts/prepare-menu-skin.ps1
$vs = & "${env:ProgramFiles(x86)}/Microsoft Visual Studio/Installer/vswhere.exe" -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vs) { throw 'Visual Studio C++ tools missing.' }
$lines = & $env:ComSpec /d /c "call `"$vs\Common7\Tools\VsDevCmd.bat`" -arch=amd64 -host_arch=amd64 >nul && set"
if ($LASTEXITCODE) { throw 'Visual Studio setup failed.' }
foreach ($line in $lines) { if ($line -match '^([^=]+)=(.*)$') { [Environment]::SetEnvironmentVariable($Matches[1], $Matches[2], 'Process') } }
$compiler = "$vs/VC/Tools/Llvm/x64/bin/clang++.exe"
$imgui = 'out/build/release/_deps/imgui-src'
New-Item -ItemType Directory -Force analysis/native-menu-assets | Out-Null
& $compiler -std=c++20 -O2 -DNDEBUG -Isrc -Isdk/runtime "-I$imgui" tests/menu_skin_test.cpp "$imgui/imgui.cpp" "$imgui/imgui_draw.cpp" "$imgui/imgui_tables.cpp" "$imgui/imgui_widgets.cpp" -o analysis/menu_skin_test.exe
if ($LASTEXITCODE) { throw 'Menu skin fixture compilation failed.' }
& ./analysis/menu_skin_test.exe
if ($LASTEXITCODE) { throw 'Menu skin fixture failed.' }
if ((Get-FileHash analysis/native-menu-assets/font-decoded.rgba -Algorithm SHA256).Hash -ne '920AB69258F03F5779B96EFEE929E96A0F10453AEA498BBF49EE7D6C17208EDF') { throw 'Original font pixels differ from the independent BC1 decode.' }
if ((Get-FileHash analysis/native-menu-assets/arrow-decoded.rgba -Algorithm SHA256).Hash -ne '068B6A85F962F17EBA817C3C12FD774A18386FED8BD5B774B88AE3E624E266C0') { throw 'Original arrow pixels differ from the independent BC1 decode.' }
Write-Output 'PASS: original font and arrow pixels match independently decoded SHA256 witnesses.'
