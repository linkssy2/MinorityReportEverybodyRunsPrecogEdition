param([ValidateRange(5,600)][int]$Seconds = 45, [string]$Scenario = 'startup')
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$build = Join-Path $root 'out/build/windows'
$sdk = Join-Path $root 'sdk'
$exe = Join-Path $build 'MinorityReport.exe'
if (Get-Process MinorityReport -ErrorAction SilentlyContinue) { throw 'A game session is already running.' }
$session = Join-Path $root ('analysis/sessions/' + [DateTime]::UtcNow.ToString('yyyyMMddTHHmmssfffffffZ'))
New-Item -ItemType Directory $session | Out-Null
$record = [ordered]@{
    started_utc = [DateTime]::UtcNow.ToString('o')
    scenario = $Scenario
    limit_seconds = $Seconds
    sdk_revision = (& git -c "safe.directory=$sdk" -C $sdk rev-parse HEAD)
    hashes = @{}
}
foreach ($name in 'MinorityReport.exe','MinorityReport.dll','MinorityReport.pdb') {
    $record.hashes[$name] = (Get-FileHash (Join-Path $build $name)).Hash
}
& git -c "safe.directory=$sdk" -C $sdk diff --binary | Set-Content (Join-Path $session 'sdk.patch')
if ($LASTEXITCODE) { throw 'Could not record SDK patch.' }
$sources = @('sdk/runtime/core/frame_csv.h', 'sdk/runtime/gpu/sampler_policy.h', 'scripts/build.ps1', 'scripts/prepare-menu-skin.ps1', 'generated/private/menu_skin_data.h', 'tools/prepare_unarmed_locomotion.py', 'generated/private/unarmed_locomotion_data.h') + @(Get-ChildItem (Join-Path $root 'src') -Recurse -File | ForEach-Object { $_.FullName.Substring($root.Length + 1) })
foreach ($relative in $sources) {
    $source = Join-Path $root $relative
    if (Test-Path $source) {
        $destination = Join-Path $session ('sources/' + $relative)
        New-Item -ItemType Directory (Split-Path $destination) -Force | Out-Null
        Copy-Item $source $destination
        $record.hashes[$relative] = (Get-FileHash $source).Hash
    }
}
Copy-Item (Join-Path $root 'config/game.toml') $session
if (Test-Path "$build/settings.toml") { Copy-Item "$build/settings.toml" $session }
if (Test-Path "$build/hdd") { Copy-Item "$build/hdd" "$session/saves-before" -Recurse }
$env:XBE_PERF = '1'
$env:XBE_FRAME_CSV = Join-Path $session 'frames.csv'
$env:MR_TIMING_TRACE = '1'
$record.diagnostics = @{}
foreach ($name in 'XBE_PERF','XBE_FRAME_CSV','MR_TIMING_TRACE','MR_PROGRESSION_TRACE','MR_FOV_TRACE','MR_CAMERA_TRACE','MR_PHYSICS_TRACE','XBE_CAPTURE_DIR') {
    $record.diagnostics[$name] = [Environment]::GetEnvironmentVariable($name, 'Process')
}
$process = Start-Process -FilePath $exe -WorkingDirectory $build -PassThru
$record.pid = $process.Id
$record | ConvertTo-Json -Depth 5 | Set-Content "$session/session.json"
Write-Output "Session $session; PID $($process.Id)"
if ($process.WaitForExit($Seconds * 1000)) { $record.ended_by = 'process exit' }
else { $process.Kill(); $process.WaitForExit(); $record.ended_by = 'deadline termination' }
$record.exit_code = $process.ExitCode
$record.finished_utc = [DateTime]::UtcNow.ToString('o')
$record | ConvertTo-Json -Depth 5 | Set-Content "$session/session.json"
if (Test-Path "$build/logs") { Copy-Item "$build/logs" "$session/logs" -Recurse }
if (Test-Path "$build/hdd") { Copy-Item "$build/hdd" "$session/saves-after" -Recurse }
if (Test-Path "$build/settings.toml") { Copy-Item "$build/settings.toml" "$session/settings-after.toml" }
Write-Output "Session ended: $($record.ended_by), exit $($record.exit_code)"

