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
# Runtime artefacts (binary + shared libs) live in bin/, not the project root.
$binDir = Join-Path $project "bin"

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
# Windows: STATIC triplet — the root runner is self-contained (no DLLs, no PATH
# ritual). The Windows loader only searches the exe's own dir + PATH, never
# subdirectories, so a dynamic build would break bare `laravelcpp` invocations.
# Unix keeps the default triplet; the runner's RPATH points into bin/.
if ($onWindows -and $toolchain) {
    $cmakeArgs += @("-DVCPKG_TARGET_TRIPLET=x64-windows-static")
    # Match the static triplet's CRT (/MT) — removes LNK4098 and makes the
    # runner independent of the VC++ redistributable too.
    $cmakeArgs += @("-DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded")
}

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

# Deploy: the runner goes to the project ROOT (it is the project's single
# entry point — everything is dispatched through laravelcpp).
# Windows: static build — nothing else to deploy, bin/ is not used.
# Unix: shared libs go into bin/ (found via the runner's RPATH $ORIGIN/bin).
$artifactDir = Split-Path -Parent $built
Copy-Item -LiteralPath $built -Destination (Join-Path $project $binary) -Force
# Multi-call alias: artisan(.exe) — same binary, dispatch via argv[0].
$artisanBinary = if ($onWindows) { "artisan.exe" } else { "artisan" }
Copy-Item -LiteralPath $built -Destination (Join-Path $project $artisanBinary) -Force
if ($onWindows) {
    Get-ChildItem -LiteralPath $artifactDir -Filter *.dll -ErrorAction SilentlyContinue | ForEach-Object {
        Write-Warning "Static triplet expected, but found a DLL beside the artefact: $($_.Name)"
    }
} else {
    New-Item -ItemType Directory -Path $binDir -Force | Out-Null
    foreach ($libDir in @("lib", "bin")) {
        Get-ChildItem -LiteralPath (Join-Path $buildDir "vcpkg_installed") -Directory -ErrorAction SilentlyContinue | ForEach-Object {
            $dir = Join-Path $_.FullName $libDir
            Get-ChildItem -LiteralPath $dir -ErrorAction SilentlyContinue |
                Where-Object { $_.Name -match '\.(so|dylib)(\.|$)' } |
                Copy-Item -Destination $binDir -Force
        }
    }
}

# No PATH shims needed: the runner is fully self-contained (Windows) and the
# artisan alias is a real executable, not a .cmd — bare `artisan serve` works
# in cmd (extension priority picks artisan.exe) and in pwsh (./artisan.exe).

Write-Host "Build complete." -ForegroundColor Green
Write-Host "From the project directory, run: laravelcpp artisan serve   (or: artisan serve)"
