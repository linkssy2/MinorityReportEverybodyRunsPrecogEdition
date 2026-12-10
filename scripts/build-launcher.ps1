param([string]$BuildDirectory = 'out/build/windows', [switch]$Test)
$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path $PSScriptRoot -Parent
$source = Join-Path $projectRoot 'launcher'
$output = [IO.Path]::GetFullPath((Join-Path $projectRoot $BuildDirectory))
New-Item -ItemType Directory -Force -Path $output | Out-Null
$framework = Join-Path $env:WINDIR 'Microsoft.NET/Framework64/v4.0.30319'
$target = if ($Test) { '/target:exe' } else { '/target:winexe' }
$arguments = @('/nologo',$target,'/platform:x64','/optimize+',
    ('/win32icon:' + (Join-Path $source 'assets/precrime-icon.ico')),
    ('/resource:' + (Join-Path $source 'assets/precrime-icon.ico') + ',Precog.Icon.ico'),
    ('/win32manifest:' + (Join-Path $source 'app.manifest')),
    ('/resource:' + (Join-Path $source 'PrecogWindow.xaml') + ',Precog.Window.xaml'),
    ('/resource:' + (Join-Path $source 'assets/precog-cover-clean.png') + ',Precog.Cover.png'))
foreach ($reference in @('System.dll','System.Core.dll','System.Web.Extensions.dll','System.Xaml.dll','System.IO.Compression.dll','System.IO.Compression.FileSystem.dll','WPF/PresentationFramework.dll','WPF/PresentationCore.dll','WPF/WindowsBase.dll')) {
    $arguments += '/reference:' + (Join-Path $framework $reference)
}
$executable = Join-Path $output 'Precog Edition Launcher.exe'
$sources = @((Join-Path $source 'Launcher.cs'), (Join-Path $source 'HdPack.cs'), (Join-Path $source 'ReleaseUpdate.cs'), (Join-Path $source 'GameInstallation.cs'))
$sources += Join-Path $source 'LaunchDiagnostics.cs'
if ($Test) {
    $executable = Join-Path $output 'PrecogLauncherTests.exe'
    $arguments += '/main:LauncherTests'
    $sources += Join-Path $source 'Tests.cs'
    $sources += Join-Path $source 'HdPackTests.cs'
    $sources += Join-Path $source 'ReleaseUpdateTests.cs'
}
& (Join-Path $framework 'csc.exe') @arguments ('/out:' + $executable) @sources
if ($LASTEXITCODE) { throw 'Launcher compilation failed.' }
if (!$Test) {
    & (Join-Path $framework 'csc.exe') @arguments /main:PrecogEdition.DirectPlay ('/out:' + (Join-Path $output 'Play Precog Edition.exe')) @sources (Join-Path $source 'DirectPlay.cs')
    if ($LASTEXITCODE) { throw 'Direct Play compilation failed.' }
    & (Join-Path $framework 'csc.exe') @arguments /main:PrecogEdition.UpdateWorker ('/out:' + (Join-Path $output 'Precog Update.exe')) @sources (Join-Path $source 'UpdateWorker.cs')
    if ($LASTEXITCODE) { throw 'Update helper compilation failed.' }
    & "$PSScriptRoot/build-shader-prep.ps1" -BuildDirectory $BuildDirectory
}
if ($Test) { & $executable; if ($LASTEXITCODE) { throw 'Launcher tests failed.' } }
Write-Output $executable
