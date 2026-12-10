param([string]$BuildDirectory='out/build/windows')
$ErrorActionPreference='Stop'
$projectRoot=Split-Path $PSScriptRoot -Parent
$vs = & "${env:ProgramFiles(x86)}/Microsoft Visual Studio/Installer/vswhere.exe" -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vs) { throw 'Visual Studio C++ tools missing.' }
$lines = & $env:ComSpec /d /c "call `"$vs\Common7\Tools\VsDevCmd.bat`" -arch=amd64 -host_arch=amd64 >nul && set"
if ($LASTEXITCODE) { throw 'Visual Studio setup failed.' }
foreach ($line in $lines) { if ($line -match '^([^=]+)=(.*)$') { [Environment]::SetEnvironmentVariable($Matches[1], $Matches[2], 'Process') } }
$python="$env:USERPROFILE/.cache/codex-runtimes/codex-primary-runtime/dependencies/python/python.exe"
& $python "$projectRoot/tools/build_shader_prep.py" --compiler "$vs/VC/Tools/Llvm/x64/bin/clang++.exe" --output "$projectRoot/$BuildDirectory"
if ($LASTEXITCODE) {throw 'Shader preparation helper build failed.'}
# Use the SDK redistributable on both Windows and Proton. Wine's built-in HLSL
# compiler does not implement every shader used by this game's catalogue.
$redist = Join-Path $env:WindowsSdkDir 'Redist/D3D/x64/d3dcompiler_47.dll'
if (!(Test-Path -LiteralPath $redist)) { throw 'Windows SDK shader compiler redistributable missing.' }
Copy-Item -LiteralPath $redist -Destination "$projectRoot/$BuildDirectory/d3dcompiler_47.dll"
$license = Join-Path $env:WindowsSdkDir "Licenses/$($env:WindowsSDKVersion.TrimEnd('\'))/sdk_license.rtf"
if (!(Test-Path -LiteralPath $license)) { throw 'Windows SDK redistribution license missing.' }
New-Item -ItemType Directory -Force "$projectRoot/$BuildDirectory/licenses" | Out-Null
Copy-Item -LiteralPath $license -Destination "$projectRoot/$BuildDirectory/licenses/windows-sdk-license.rtf"
Copy-Item -LiteralPath "$projectRoot/sdk/runtime/gpu/cacao/LICENSE.txt" -Destination "$projectRoot/$BuildDirectory/licenses/fidelityfx-cacao.txt"
