# Installs OpenVoice.vst3 into the folder Wave Link scans:
# C:\Program Files\Common Files\VST3

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $MyInvocation.MyCommand.Path
$src = Join-Path $root "dist\OpenVoice.vst3"
if (-not (Test-Path $src)) {
    $built = Get-ChildItem -Path (Join-Path $root "build") -Recurse -Directory -Filter "OpenVoice.vst3" -ErrorAction SilentlyContinue |
        Select-Object -First 1
    if ($built) { $src = $built.FullName }
}
if (-not (Test-Path $src)) {
    throw "OpenVoice.vst3 was not found. Build the plugin first."
}

$destRoot = "C:\Program Files\Common Files\VST3"
$dest = Join-Path $destRoot "OpenVoice.vst3"
$legacy = Join-Path $destRoot "VoiceFocus.vst3"

function Install-Plugin {
    New-Item -ItemType Directory -Force -Path $destRoot | Out-Null
    if (Test-Path $dest) { Remove-Item -Recurse -Force $dest }
    if (Test-Path $legacy) { Remove-Item -Recurse -Force $legacy }
    Copy-Item -Recurse -Force $src $dest
    Write-Host "Installed to $dest"
}

$isAdmin = ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).
    IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)

if ($isAdmin) {
    Install-Plugin
} else {
    $arg = "-NoProfile -ExecutionPolicy Bypass -File `"$PSCommandPath`""
    Start-Process -FilePath "powershell.exe" -Verb RunAs -ArgumentList $arg -Wait
}

Write-Host "Restart Wave Link, then add Open Voice from a channel's effects list."
