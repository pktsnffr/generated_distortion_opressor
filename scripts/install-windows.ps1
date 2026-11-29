param(
    [string]$BuildDirectory = "build/windows",
    [string]$Configuration = "Release",
    [string]$Destination = "$env:CommonProgramFiles\VST3"
)
$ErrorActionPreference = "Stop"

# Retain the previous install entry point while sharing the supported command-line workflow.
& (Join-Path $PSScriptRoot 'windows.ps1') -Action Install -BuildDirectory $BuildDirectory -Configuration $Configuration -Destination $Destination
