$ErrorActionPreference = 'Stop'
$repoRoot = (Resolve-Path (Join-Path $PSScriptRoot '../..')).Path
$buildDir = Join-Path $PSScriptRoot 'build'
$outputDir = Join-Path $repoRoot 'docs/images'
cmake -S $PSScriptRoot -B $buildDir
if ($LASTEXITCODE -ne 0) { throw 'CMake configuration failed' }
cmake --build $buildDir --config Release
if ($LASTEXITCODE -ne 0) { throw 'Simulator build failed' }
$executable = Join-Path $buildDir 'Release/planetarium_sim.exe'
if (!(Test-Path -LiteralPath $executable)) { $executable = Join-Path $buildDir 'planetarium_sim' }
& $executable $outputDir
if ($LASTEXITCODE -ne 0) { throw 'Simulator execution failed' }
if (Get-Command magick -ErrorAction SilentlyContinue) {
    Get-ChildItem -LiteralPath $outputDir -Filter '*.png' | ForEach-Object {
        magick $_.FullName -define png:compression-level=9 $_.FullName
        if ($LASTEXITCODE -ne 0) { throw 'PNG optimization failed' }
    }
}
