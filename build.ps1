$ErrorActionPreference = "Stop"
Set-Location -LiteralPath $PSScriptRoot

$includeArgs = @("-I.", "-Iframework")
$sources = @(
    "bootstrap/app.cpp",
    "bootstrap/providers.cpp",
    "bootstrap/helpers.cpp",
    "config/app.cpp",
    "routes/web.cpp",
    "routes/api.cpp"
)

$isWindowsHost = ($env:OS -eq "Windows_NT")
$serverLibs = @()
if ($isWindowsHost) { $serverLibs += "-lws2_32" }

$staging = Join-Path $PSScriptRoot "laravelcpp.build"
if (Test-Path -LiteralPath $staging) { Remove-Item -LiteralPath $staging -Force }

Write-Host "Building laravelcpp (single binary) ..." -ForegroundColor Cyan
g++ -std=c++17 @includeArgs -o $staging "laravelcpp.cpp" "public/http_cli.cpp" @sources @serverLibs
if ($LASTEXITCODE -ne 0) { throw "Build failed." }

Copy-Item -LiteralPath $staging -Destination (Join-Path $PSScriptRoot "laravelcpp") -Force
if ($isWindowsHost) {
    Copy-Item -LiteralPath $staging -Destination (Join-Path $PSScriptRoot "laravelcpp.exe") -Force

    $shim = "@echo off`r`n`"%~dp0laravelcpp.exe`" %*`r`n"
    Set-Content -LiteralPath (Join-Path $PSScriptRoot "laravelcpp.cmd") -Value $shim -NoNewline

    $artisanShim = "@echo off`r`n`"%~dp0laravelcpp.exe`" artisan %*`r`n"
    Set-Content -LiteralPath (Join-Path $PSScriptRoot "artisan.cmd") -Value $artisanShim -NoNewline
}
Remove-Item -LiteralPath $staging -Force

Write-Host "Build complete." -ForegroundColor Green
Write-Host "From this project directory, run: laravelcpp artisan serve   (or .\\laravelcpp artisan serve)" -ForegroundColor Green
