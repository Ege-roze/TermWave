[CmdletBinding()]
param([ValidateSet('Release','Debug')][string]$Configuration = 'Release')
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$cmakeCommand = Get-Command cmake -ErrorAction SilentlyContinue
$cmake = if ($cmakeCommand) { $cmakeCommand.Source } else { $null }
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$vs = $null
if (Test-Path -LiteralPath $vswhere) {
    $installations = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -format json | ConvertFrom-Json
    $vs = $installations | Select-Object -First 1
}
if (-not $cmake -and $vs) {
    $candidate = Join-Path $vs.installationPath 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
    if (Test-Path -LiteralPath $candidate) { $cmake = $candidate }
}
if (-not $cmake -or -not $vs) {
    throw 'Visual Studio Installer > C++ ile masaustu gelistirme ve CMake araclarini kur. Sonra build.cmd dosyasini tekrar calistir.'
}
$capabilities = & $cmake -E capabilities | ConvertFrom-Json
$major = ([version]$vs.installationVersion).Major
$generator = $capabilities.generators | Where-Object { $_.name -like "Visual Studio $major *" } | Select-Object -First 1
if (-not $generator) { throw 'CMake surumu kurulu Visual Studio surumunu desteklemiyor. Visual Studio Installer ile CMake araclarini guncelle.' }
$build = Join-Path $root 'build-windows'
& $cmake -S $root -B $build -G $generator.name -A x64 -DBUILD_TESTING=ON
if ($LASTEXITCODE -ne 0) { throw 'CMake yapilandirmasi basarisiz.' }
& $cmake --build $build --config $Configuration --parallel
if ($LASTEXITCODE -ne 0) { throw 'Derleme basarisiz.' }
$ctest = Join-Path (Split-Path $cmake -Parent) 'ctest.exe'
& $ctest --test-dir $build -C $Configuration --output-on-failure
if ($LASTEXITCODE -ne 0) { throw 'Testler gecemedi; bu surum hazir olarak kopyalanmadi.' }
$bin = Join-Path $root 'bin'
New-Item -ItemType Directory -Path $bin -Force | Out-Null
Copy-Item -LiteralPath (Join-Path $build "$Configuration\termwave.exe") -Destination (Join-Path $bin 'termwave.exe') -Force
Write-Host "Derleme ve testler tamamlandi: $bin\termwave.exe" -ForegroundColor Cyan
