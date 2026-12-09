# Cross-platform build (Windows/Linux/macOS) — single source of truth.
# Lives in tools/ (kept out of the project root). The .sh scripts are 2-line
# shims that exec this file via pwsh; pwsh is already a hard dependency (the
# CMake vendor resolution step requires it), so no new requirement.
# Requires: cmake, a C++17 compiler, vcpkg (auto-detected), pwsh 7.
param(
    # Skip vendor resolution even if the manifest changed (use vendor/ as-is).
    [switch]$SkipVendor
)

$ErrorActionPreference = "Stop"
# Project root = parent of this script's directory (tools/).
$project = Split-Path -Parent $PSScriptRoot
Set-Location -LiteralPath $project

$onWindows = $IsWindows -or ($env:OS -eq "Windows_NT")
$binary = if ($onWindows) { "laravelcpp.exe" } else { "laravelcpp" }

# Resolve Composer-style packages into vendor/ when manifest changed.
if (-not $SkipVendor -and (
    -not (Test-Path -LiteralPath "vendor/packages.cmake") -or
    (Get-Item -LiteralPath "laravelcpp.json").LastWriteTime -gt (Get-Item -LiteralPath "vendor/packages.cmake").LastWriteTime)) {
    & pwsh -NoProfile -File (Join-Path $PSScriptRoot "vendor.ps1")
    if ($LASTEXITCODE -ne 0) { throw "Package resolution failed." }
}

# Locate vcpkg toolchain: VCPKG_ROOT env, or conventional install locations.
function Find-Toolchain {
    $root = if ($env:VCPKG_ROOT) { $env:VCPKG_ROOT }
            elseif ($onWindows -and (Test-Path "C:\vcpkg")) { "C:\vcpkg" }
            elseif (Test-Path (Join-Path $HOME "vcpkg")) { Join-Path $HOME "vcpkg" }
            elseif (Test-Path "/opt/vcpkg") { "/opt/vcpkg" }
    if ($root) {
        $toolchain = Join-Path $root "scripts/buildsystems/vcpkg.cmake"
        if (Test-Path -LiteralPath $toolchain) { return $toolchain }
    }
    return ""
}

$toolchain = Find-Toolchain
if (-not $toolchain) {
    Write-Warning "VCPKG_ROOT not set and no vcpkg in conventional locations. Native deps (argon2, openssl, curl) may fail to link."
}

$buildDir = Join-Path $project "build"
$cmakeArgs = @("-B", $buildDir, "-S", ".")
if ($toolchain) { $cmakeArgs += @("-DCMAKE_TOOLCHAIN_FILE=$toolchain") }

Write-Host "Configuring (CMake + vcpkg manifest) ..." -ForegroundColor Cyan
cmake @cmakeArgs
if ($LASTEXITCODE -ne 0) { throw "CMake configure failed." }

Write-Host "Building laravelcpp ..." -ForegroundColor Cyan
cmake --build $buildDir --config Release
if ($LASTEXITCODE -ne 0) { throw "Build failed." }

# Locate the built artefact (multi-config generators use Release/, single-config don't).
$candidates = @(
    (Join-Path $buildDir "Release/laravelcpp"),
    (Join-Path $buildDir "Release/laravelcpp.exe"),
    (Join-Path $buildDir "laravelcpp"),
    (Join-Path $buildDir "laravelcpp.exe")
)
$built = $candidates | Where-Object { Test-Path -LiteralPath $_ } | Select-Object -First 1
if (-not $built) { throw "Build artefact not found in $buildDir." }

# Copy artefact + ALL runtime libraries sitting beside it in the build dir.
# CMake/vcpkg already placed every needed DLL next to the artefact, so this
# stays correct as dependencies change — no per-DLL list to maintain.
$artifactDir = Split-Path -Parent $built
Copy-Item -LiteralPath $built -Destination (Join-Path $project $binary) -Force
if ($onWindows) {
    # Windows convention: also keep the extensionless copy for uniform docs.
    Copy-Item -LiteralPath $built -Destination (Join-Path $project "laravelcpp") -Force
    Get-ChildItem -LiteralPath $artifactDir -Filter *.dll -ErrorAction SilentlyContinue |
        Where-Object { $_.Name -notlike "*selftest*" } |
        Copy-Item -Destination $project -Force
} else {
    # Unix: vcpkg dynamic libs land in vcpkg_installed/<triplet>/lib (and bin).
    foreach ($libDir in @("lib", "bin")) {
        Get-ChildItem -LiteralPath (Join-Path $buildDir "vcpkg_installed") -Directory -ErrorAction SilentlyContinue | ForEach-Object {
            $dir = Join-Path $_.FullName $libDir
            Get-ChildItem -LiteralPath $dir -ErrorAction SilentlyContinue |
                Where-Object { $_.Name -match '\.(so|dylib)(\.|$)' } |
                Copy-Item -Destination $project -Force
        }
    }
}

# Windows command shims (project root).
if ($onWindows) {
    $shim = "@echo off`r`n`"%~dp0laravelcpp.exe`" %*`r`n"
    Set-Content -LiteralPath (Join-Path $project "laravelcpp.cmd") -Value $shim -NoNewline
    $artisanShim = "@echo off`r`n`"%~dp0laravelcpp.exe`" artisan %*`r`n"
    Set-Content -LiteralPath (Join-Path $project "artisan.cmd") -Value $artisanShim -NoNewline
}

Write-Host "Build complete." -ForegroundColor Green
Write-Host "From the project directory, run: ./$binary artisan serve   (or .\laravelcpp.cmd artisan serve)"
