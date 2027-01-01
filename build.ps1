$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $MyInvocation.MyCommand.Path
$portableCmake = Join-Path $root "tools\cmake-4.5.2-windows-x86_64\bin\cmake.exe"
$portableMingw = Join-Path $root "tools\winlibs\mingw64\bin"

if (Test-Path $portableMingw) {
    $env:Path = "$portableMingw;" + $env:Path
}

$cmakeCmd = Get-Command cmake -ErrorAction SilentlyContinue
if (Test-Path $portableCmake) {
    $cmake = $portableCmake
} elseif ($cmakeCmd) {
    $cmake = $cmakeCmd.Source
} else {
    throw "CMake not found. Install CMake or place a portable copy under tools\."
}

$gcc = Get-Command gcc -ErrorAction SilentlyContinue
$gxx = Get-Command g++ -ErrorAction SilentlyContinue
if (-not $gcc -or -not $gxx) {
    throw "MinGW g++ not found. Install MinGW-w64 or place a portable copy under tools\."
}

& (Join-Path $root "scripts\prepare-deps.ps1")

$build = Join-Path $root "build"
New-Item -ItemType Directory -Force -Path $build | Out-Null

& $cmake -S $root -B $build -G "MinGW Makefiles" `
    -DCMAKE_BUILD_TYPE=Release `
    -DCMAKE_C_COMPILER="$($gcc.Source)" `
    -DCMAKE_CXX_COMPILER="$($gxx.Source)" `
    -DSMTG_CREATE_PLUGIN_LINK=0 `
    -DSMTG_ENABLE_VSTGUI_SUPPORT=0
if ($LASTEXITCODE -ne 0) { throw "CMake configure failed" }

& $cmake --build $build --config Release --target OpenVoice -j 8
if ($LASTEXITCODE -ne 0) { throw "Build failed" }

$built = Get-ChildItem -Path $build -Recurse -Directory -Filter "OpenVoice.vst3" | Select-Object -First 1
if (-not $built) { throw "OpenVoice.vst3 bundle was not produced" }

$dist = Join-Path $root "dist"
if (Test-Path $dist) { Remove-Item -Recurse -Force $dist }
New-Item -ItemType Directory -Force -Path $dist | Out-Null
Copy-Item -Recurse -Force $built.FullName (Join-Path $dist "OpenVoice.vst3")
Write-Host "Built $($built.FullName)"
Write-Host "Copied to $dist\OpenVoice.vst3"
