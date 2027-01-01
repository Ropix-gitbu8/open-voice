$ErrorActionPreference = "Stop"
$root = Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path)
$rnnoise = Join-Path $root "third_party\rnnoise"
$sdkHeader = Join-Path $root "third_party\vst3sdk\public.sdk\source\vst\utility\alignedalloc.h"
$patch = Join-Path $root "patches\mingw-alignedalloc.patch"

if (-not (Test-Path (Join-Path $rnnoise "src\denoise.c"))) {
    throw "RNNoise submodule is missing. Run: git submodule update --init --recursive"
}
if (-not (Test-Path $sdkHeader)) {
    throw "VST3 SDK submodule is missing. Run: git submodule update --init --recursive"
}

$modelC = Join-Path $rnnoise "src\rnnoise_data.c"
if (-not (Test-Path $modelC)) {
    $hash = (Get-Content (Join-Path $rnnoise "model_version") -Raw).Trim()
    $archive = Join-Path $rnnoise "rnnoise_data-$hash.tar.gz"
    $url = "https://media.xiph.org/rnnoise/models/rnnoise_data-$hash.tar.gz"
    Write-Host "Downloading RNNoise model $hash"
    Invoke-WebRequest -Uri $url -OutFile $archive
    $actual = (Get-FileHash $archive -Algorithm SHA256).Hash.ToLowerInvariant()
    if ($actual -ne $hash.ToLowerInvariant()) {
        Remove-Item $archive -Force
        throw "RNNoise model checksum mismatch."
    }
    tar -xzf $archive -C $rnnoise
}

$headerText = Get-Content $sdkHeader -Raw
if ($headerText -notmatch "__MINGW32__") {
    Write-Host "Applying MinGW aligned-allocation patch"
    git -C (Join-Path $root "third_party\vst3sdk\public.sdk") apply $patch
    if ($LASTEXITCODE -ne 0) { throw "Failed to apply MinGW patch" }
}

Write-Host "Dependencies are ready."
