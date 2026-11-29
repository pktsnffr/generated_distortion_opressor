[CmdletBinding()]
param(
    [ValidateSet('Configure', 'Build', 'Test', 'Package', 'Install')]
    [string]$Action = 'Build',
    [string]$BuildDirectory = 'build/windows',
    [ValidateSet('Release', 'Debug', 'RelWithDebInfo')]
    [string]$Configuration = 'Release',
    [ValidateRange(1, 64)][int]$Jobs = 4,
    [string]$Destination = "$env:CommonProgramFiles\VST3",
    [string]$StageDirectory = 'dist/windows'
)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
if ([Environment]::OSVersion.Platform -ne [PlatformID]::Win32NT) { throw 'This script requires Windows x64.' }
$repo = Split-Path -Parent $PSScriptRoot

# Paths are repository-relative so the same commands work from any current directory.
function Resolve-ProjectPath([string]$Path) {
    if ([IO.Path]::IsPathRooted($Path)) { return [IO.Path]::GetFullPath($Path) }
    return [IO.Path]::GetFullPath((Join-Path $repo $Path))
}
function Invoke-Checked([string]$Program, [string[]]$Arguments) {
    & $Program @Arguments
    if ($LASTEXITCODE -ne 0) { throw "$Program failed with exit code $LASTEXITCODE" }
}
function Find-BuildTools {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (Test-Path -LiteralPath $vswhere) {
        $found = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
        if ($LASTEXITCODE -eq 0 -and $found) { return ($found | Select-Object -First 1).Trim() }
    }
    return $null
}
function Find-Program([string]$Name, [string[]]$Candidates) {
    $command = Get-Command $Name -ErrorAction SilentlyContinue
    if ($command) { return $command.Source }
    foreach ($candidate in $Candidates) {
        if ($candidate -and (Test-Path -LiteralPath $candidate)) { return $candidate }
    }
    throw "$Name not found. Install CMake and Ninja, or the C++ Build Tools CMake component."
}

# Activate the x64 command-line compiler; the IDE and solution/project generators are not used.
$tools = Find-BuildTools
if ($Action -in @('Configure', 'Build')) {
    if ($tools) {
        Import-Module (Join-Path $tools 'Common7\Tools\Microsoft.VisualStudio.DevShell.dll')
        Enter-VsDevShell -VsInstallPath $tools -SkipAutomaticLocation -DevCmdArguments '-arch=x64 -host_arch=x64' | Out-Null
    }
    if (-not (Get-Command cl.exe -ErrorAction SilentlyContinue) -or $env:VSCMD_ARG_TGT_ARCH -ne 'x64') {
        throw 'Install Microsoft C++ Build Tools with the x64 compiler and Windows SDK, then rerun this command. No IDE is required.'
    }
}
$cmakeCandidates = @((Join-Path $env:ProgramFiles 'CMake\bin\cmake.exe'))
if ($tools) { $cmakeCandidates += Join-Path $tools 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe' }
$cmake = Find-Program 'cmake.exe' $cmakeCandidates
$build = Resolve-ProjectPath $BuildDirectory
$bundle = Join-Path $build "DistortionOppressor_artefacts\$Configuration\VST3\Distortion Oppressor.vst3"

function Assert-Bundle {
    $module = Join-Path $bundle 'Contents\x86_64-win\Distortion Oppressor.vst3'
    if (-not (Test-Path -LiteralPath $module)) { throw 'Windows x64 VST3 missing. Run -Action Build first.' }
}

# Build always configures first, then invokes Ninja. Test/package/install use those retained outputs.
switch ($Action) {
    { $_ -in 'Configure', 'Build' } {
        $ninjaCandidates = @()
        if ($tools) { $ninjaCandidates += Join-Path $tools 'Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja\ninja.exe' }
        $ninja = Find-Program 'ninja.exe' $ninjaCandidates
        Invoke-Checked $cmake @('-S', $repo, '-B', $build, '-G', 'Ninja', "-DCMAKE_BUILD_TYPE=$Configuration", "-DCMAKE_MAKE_PROGRAM=$ninja", '-DCMAKE_C_COMPILER=cl.exe', '-DCMAKE_CXX_COMPILER=cl.exe')
        if ($Action -eq 'Build') { Invoke-Checked $cmake @('--build', $build, '--parallel', "$Jobs") }
    }
    'Test' {
        $ctest = Join-Path (Split-Path -Parent $cmake) 'ctest.exe'
        Invoke-Checked $ctest @('--test-dir', $build, '-C', $Configuration, '--output-on-failure', '--no-tests=error')
    }
    'Package' {
        Assert-Bundle
        $stage = Resolve-ProjectPath $StageDirectory
        Invoke-Checked $cmake @('--install', $build, '--config', $Configuration, '--component', 'plugin', '--prefix', $stage)
        foreach ($name in @('README.md', 'LICENSE', 'THIRD_PARTY_NOTICES.md')) {
            Copy-Item -LiteralPath (Join-Path $repo $name) -Destination $stage -Force
        }
        Copy-Item -LiteralPath (Join-Path $repo 'assets\OFL-UnifrakturCook.txt') -Destination $stage -Force
        $docs = Join-Path $stage 'docs'
        New-Item -ItemType Directory -Force -Path $docs | Out-Null
        Copy-Item -Path (Join-Path $repo 'docs\*') -Destination $docs -Recurse -Force
        $zip = Join-Path (Split-Path -Parent $stage) 'Distortion-Oppressor-Windows-x64.zip'
        Compress-Archive -Path (Join-Path $stage '*') -DestinationPath $zip -Force
        Write-Host $zip
    }
    'Install' {
        Assert-Bundle
        $target = Resolve-ProjectPath $Destination
        New-Item -ItemType Directory -Force -Path $target | Out-Null
        Copy-Item -LiteralPath $bundle -Destination $target -Recurse -Force
        $installedModule = Join-Path $target 'Distortion Oppressor.vst3\Contents\x86_64-win\Distortion Oppressor.vst3'
        $version = [Diagnostics.FileVersionInfo]::GetVersionInfo($installedModule).ProductVersion
        Write-Host "Installed version $version`: $installedModule"
    }
}
