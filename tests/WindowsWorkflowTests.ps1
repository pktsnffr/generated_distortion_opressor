$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent $PSScriptRoot
$script = Join-Path $repo 'scripts\windows.ps1'
$build = Join-Path $repo 'build\windows'

# Exercise the documented package and install actions twice, including paths with spaces.
1..2 | ForEach-Object {
    & $script -Action Package
    & $script -Action Install -Destination (Join-Path $build 'install check')
}
$bundle = Join-Path $build 'install check\Distortion Oppressor.vst3\Contents\x86_64-win\Distortion Oppressor.vst3'
if (-not (Test-Path -LiteralPath $bundle)) { throw 'Install did not preserve the complete bundle.' }
$bytes = [IO.File]::ReadAllBytes($bundle)
$peOffset = [BitConverter]::ToInt32($bytes, 0x3c)
if ([BitConverter]::ToUInt16($bytes, $peOffset + 4) -ne 0x8664) { throw 'Installed module is not Windows x64.' }
$version = [Diagnostics.FileVersionInfo]::GetVersionInfo($bundle).ProductVersion
$project = Get-Content (Join-Path $repo 'CMakeLists.txt') -Raw
$expected = [regex]::Match($project, 'project\(DistortionOppressor VERSION ([0-9]+\.[0-9]+\.[0-9]+)').Groups[1].Value
if (-not $expected -or $version -ne $expected) { throw "Installed version was $version, expected $expected." }
$cache = Get-Content (Join-Path $build 'CMakeCache.txt') -Raw
if ($cache -notmatch 'CMAKE_GENERATOR:INTERNAL=Ninja') { throw 'Build did not use Ninja.' }
if (-not (Test-Path (Join-Path $repo 'dist\Distortion-Oppressor-Windows-x64.zip'))) { throw 'Package ZIP missing.' }
if (-not (Test-Path (Join-Path $repo 'dist\windows\docs\ATTUNEMENT.md'))) { throw 'Packaged routing guide missing.' }
Write-Host 'Windows workflow passed.'
