# Builds sonic-pocket.exe on Windows with plain PowerShell. No git, no vcpkg.
# Needs: CMake and Visual Studio 2022 Build Tools (C++ workload):
#   winget install Kitware.CMake
#   winget install Microsoft.VisualStudio.2022.BuildTools --override "--add Microsoft.VisualStudio.Workload.VCTools --includeRecommended --passive"
# Usage (from this folder):  powershell -ExecutionPolicy Bypass -File .\build-windows.ps1
$ErrorActionPreference = "Stop"
# 3.4 or later: the frontend uses SDL_SCALEMODE_PIXELART (the "sharp" scale mode).
$SdlVersion = "3.4.8"
$Root = $PSScriptRoot
$Deps = Join-Path $Root "deps"
$SdlDir = Join-Path $Deps "SDL3-$SdlVersion"

if (-not (Get-Command cmake -ErrorAction SilentlyContinue)) {
    $cm = "C:\Program Files\CMake\bin"
    if (Test-Path "$cm\cmake.exe") { $env:Path += ";$cm" } else { throw "CMake not found. Run: winget install Kitware.CMake (then open a new PowerShell)." }
}

if (-not (Test-Path $SdlDir)) {
    New-Item -ItemType Directory -Force $Deps | Out-Null
    $zip = Join-Path $Deps "SDL3-devel-$SdlVersion-VC.zip"
    $url = "https://github.com/libsdl-org/SDL/releases/download/release-$SdlVersion/SDL3-devel-$SdlVersion-VC.zip"
    Write-Host "Downloading SDL3 $SdlVersion development files..."
    [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
    Invoke-WebRequest -Uri $url -OutFile $zip
    Expand-Archive -Path $zip -DestinationPath $Deps -Force
    Remove-Item $zip
}
if (-not (Test-Path (Join-Path $SdlDir "cmake\SDL3Config.cmake"))) { throw "SDL3 files not found in $SdlDir" }

$Build = Join-Path $Root "build"
cmake -S $Root -B $Build -G "Visual Studio 17 2022" -A x64 "-DCMAKE_PREFIX_PATH=$SdlDir"
if ($LASTEXITCODE -ne 0) { throw "CMake configure failed" }
cmake --build $Build --config Release --target sonic-pocket spa-headless
if ($LASTEXITCODE -ne 0) { throw "Build failed" }

Copy-Item (Join-Path $SdlDir "lib\x64\SDL3.dll") (Join-Path $Build "Release\SDL3.dll") -Force
Write-Host ""
Write-Host "Done: $Build\Release\sonic-pocket.exe"
Write-Host "Run:  .\build\Release\sonic-pocket.exe [C:\path\to\cartridge.ngc]   (without a path it looks beside the exe, then asks)"
