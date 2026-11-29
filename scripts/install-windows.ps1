param(
    [string]$BuildDirectory = "build",
    [string]$Configuration = "Release",
    [string]$Destination = "$env:CommonProgramFiles\VST3"
)
$ErrorActionPreference = "Stop"

# Copy the whole VST3 bundle, preserving architecture and resource directories.
$root = Split-Path -Parent $PSScriptRoot
$source = Join-Path $root "$BuildDirectory\DistortionOppressor_artefacts\$Configuration\VST3\Distortion Oppressor.vst3"
$module = Join-Path $source "Contents\x86_64-win\Distortion Oppressor.vst3"
if (-not (Test-Path -LiteralPath $module)) {
    throw "Windows x64 VST3 not found at $module. Build the Release VST3 target first."
}
New-Item -ItemType Directory -Force -Path $Destination | Out-Null
Copy-Item -LiteralPath $source -Destination $Destination -Recurse -Force
Write-Host "Installed Distortion Oppressor to $Destination"
Write-Host "In Ableton Live: Preferences > Plug-Ins > enable VST3 system folders > Rescan."
