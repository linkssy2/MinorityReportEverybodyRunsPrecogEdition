$ErrorActionPreference='Stop'
Set-Location (Split-Path $PSScriptRoot -Parent)
$vs=& "${env:ProgramFiles(x86)}/Microsoft Visual Studio/Installer/vswhere.exe" -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
$lines=& $env:ComSpec /d /c "call `"$vs\Common7\Tools\VsDevCmd.bat`" -arch=amd64 -host_arch=amd64 >nul && set"
if ($LASTEXITCODE) { throw 'VS setup failed' }
foreach($line in $lines){if($line -match '^([^=]+)=(.*)$'){[Environment]::SetEnvironmentVariable($Matches[1],$Matches[2],'Process')}}
$compiler="$vs/VC/Tools/Llvm/x64/bin/clang++.exe"
$env:MR_CAMERA_TRACE='1';$env:MR_PHYSICS_TRACE='1';$env:MR_PROGRESSION_TRACE='1';$env:MR_TIMING_TRACE='1'
foreach($name in @('camera','fov','physics','pc_crouch','weapon_magazine','storage','progression_movement','weapon_wheel_time')){
    & $compiler -std=c++20 -O2 -DNDEBUG -DXBE_QUIET_RELEASE -Isdk/runtime -Isrc -Igenerated/game "tests/${name}_test.cpp" -o "analysis/quiet-release/${name}_test.exe"
    if($LASTEXITCODE){throw "$name compile failed"}
    & "./analysis/quiet-release/${name}_test.exe"
    if($LASTEXITCODE){throw "$name checks failed"}
}
& $compiler -std=c++20 -O2 -DNDEBUG -DXBE_QUIET_RELEASE -Isdk/runtime tests/quiet_release_test.cpp sdk/runtime/core/log.cpp -o analysis/quiet-release/quiet_test.exe
if($LASTEXITCODE){throw 'Quiet fixture compile failed'}
$testOutput="analysis/quiet-release/errors-$([Guid]::NewGuid().ToString('N'))"
& ./analysis/quiet-release/quiet_test.exe $testOutput
if($LASTEXITCODE){throw 'Quiet fixture failed'}
'PASS quiet release contracts, hostile environment, no trace argument evaluation, bounded error reporting'
