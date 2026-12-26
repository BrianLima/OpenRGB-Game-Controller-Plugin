# Builds the plugin with Qt 6.8.3 and Visual Studio 2022's C++ tools, the versions OpenRGB 1.1 is built with.
#   .\build.ps1          builds out\OpenRGBGameControllerPlugin.dll
#   .\build.ps1 -Test    builds and runs the tests; -Only runs those whose name contains the text
param([switch]$Test, [string]$Only = '', [string]$Qt = $(if ($env:QT_ROOT_DIR) { $env:QT_ROOT_DIR } else { 'C:\Qt\6.8.3\msvc2022_64' }))
$ErrorActionPreference = 'Stop'
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vs = & $vswhere -products * -version '[17,18)' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath | Select-Object -First 1
if (-not $vs) { throw 'The C++ tools of Visual Studio 2022 were not found.' }
if (-not (Test-Path "$Qt\bin\qmake.exe")) { throw "Qt was not found in $Qt." }
$project = if ($Test) { 'tests\Tests.pro' } else { 'GameControllerPlugin.pro' }
$dir = Join-Path $PSScriptRoot $(if ($Test) { 'out\tests' } else { 'out' })
New-Item -ItemType Directory -Force $dir | Out-Null
# One program per processor core; nmake itself builds one file at a time.
$env:CL = '/MP'
$env:PATH = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer;$Qt\bin;$env:PATH"
$lines = cmd /c "`"$vs\VC\Auxiliary\Build\vcvarsall.bat`" x64 >nul && cd /d `"$dir`" && qmake `"$PSScriptRoot\$project`" && nmake /nologo 2>&1"
if ($LASTEXITCODE -ne 0) { $lines | Where-Object { $_ -match 'error|fatal' } | Select-Object -First 40 | Write-Output; throw 'The build failed.' }
$lines | Where-Object { $_ -match 'warning' } | Select-Object -Unique | Write-Output
if ($Test) {
    $env:QT_QPA_PLATFORM = 'offscreen'
    if ($Only) { & "$dir\Tests.exe" $Only; exit $LASTEXITCODE }
    # Four parts at the same time.
    $parts = 1..4 | ForEach-Object { $p = Start-Process "$dir\Tests.exe" "$_/4" -NoNewWindow -PassThru -RedirectStandardOutput "$dir\part$_.txt"; $null = $p.Handle; $p }
    $parts | Wait-Process
    1..4 | ForEach-Object { Get-Content "$dir\part$_.txt" }
    exit [int](@($parts | Where-Object { $_.ExitCode -ne 0 }).Count -gt 0)
}
Write-Output "Built $dir\OpenRGBGameControllerPlugin.dll"
