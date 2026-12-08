$ErrorActionPreference = "Stop"
Set-Location -LiteralPath $PSScriptRoot

# Resolve Composer-style packages into vendor/ when manifest changed.
if (-not (Test-Path -LiteralPath "vendor/packages.cmake") -or
    (Get-Item -LiteralPath "laravelcpp.json").LastWriteTime -gt (Get-Item -LiteralPath "vendor/packages.cmake").LastWriteTime) {
    & pwsh -NoProfile -File (Join-Path $PSScriptRoot "tools/vendor.ps1")
    if ($LASTEXITCODE -ne 0) { throw "Package resolution failed." }
}

# Locate vcpkg: VCPKG_ROOT env, or C:\vcpkg default, or skip (no native deps).
$toolchain = ""
if ($env:VCPKG_ROOT -and (Test-Path "$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake")) {
    $toolchain = "$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake"
} elseif (Test-Path "C:\vcpkg\scripts\buildsystems\vcpkg.cmake") {
    $toolchain = "C:\vcpkg\scripts\buildsystems\vcpkg.cmake"
}

if (-not $toolchain) {
    Write-Warning "VCPKG_ROOT not set and C:\vcpkg not found. Native deps (argon2) may fail to link."
}

$buildDir = Join-Path $PSScriptRoot "build"
$cmakeArgs = @("-B", $buildDir, "-S", ".")
if ($toolchain) { $cmakeArgs += @("-DCMAKE_TOOLCHAIN_FILE=$toolchain") }

Write-Host "Configuring (CMake + vcpkg manifest) ..." -ForegroundColor Cyan
cmake @cmakeArgs
if ($LASTEXITCODE -ne 0) { throw "CMake configure failed." }

Write-Host "Building laravelcpp ..." -ForegroundColor Cyan
cmake --build $buildDir --config Release
if ($LASTEXITCODE -ne 0) { throw "Build failed." }

# Copy artefact to project root. Multi-config generators (MSVC) put output in
# build/<config>/; single-config in build/.
$candidates = @(
    (Join-Path $buildDir "Release/laravelcpp.exe"),
    (Join-Path $buildDir "laravelcpp.exe"),
    (Join-Path $buildDir "Release/laravelcpp"),
    (Join-Path $buildDir "laravelcpp")
)
$built = $candidates | Where-Object { Test-Path -LiteralPath $_ } | Select-Object -First 1
if (-not $built) { throw "Build artefact not found in $buildDir." }
Copy-Item -LiteralPath $built -Destination (Join-Path $PSScriptRoot "laravelcpp") -Force
if ($env:OS -eq "Windows_NT") {
    Copy-Item -LiteralPath $built -Destination (Join-Path $PSScriptRoot "laravelcpp.exe") -Force
    $shim = "@echo off`r`n`"%~dp0laravelcpp.exe`" %*`r`n"
    Set-Content -LiteralPath (Join-Path $PSScriptRoot "laravelcpp.cmd") -Value $shim -NoNewline
    $artisanShim = "@echo off`r`n`"%~dp0laravelcpp.exe`" artisan %*`r`n"
    Set-Content -LiteralPath (Join-Path $PSScriptRoot "artisan.cmd") -Value $artisanShim -NoNewline
}
# Copy argon2.dll next to binary so runtime resolves it.
$dllSrc = Join-Path $buildDir "vcpkg_installed/x64-windows/bin/argon2.dll"
if (Test-Path -LiteralPath $dllSrc) {
    Copy-Item -LiteralPath $dllSrc -Destination $PSScriptRoot -Force
}

Write-Host "Build complete." -ForegroundColor Green
Write-Host "From this project directory, run: laravelcpp artisan serve   (or .\laravelcpp artisan serve)" -ForegroundColor Green
