# Cross-platform serve (Windows/Linux/macOS) — build then run the dev server.
param(
    [string]$HostName = "127.0.0.1",
    [int]$Port = 8000,
    [switch]$SkipBuild
)

$ErrorActionPreference = "Stop"
Set-Location -LiteralPath $PSScriptRoot

$isWindows = $IsWindows -or ($env:OS -eq "Windows_NT")
$binary = if ($isWindows) { ".\laravelcpp.exe" } else { "./laravelcpp" }

if (-not $SkipBuild) {
    & "$PSScriptRoot/build.ps1"
}

Write-Host ""
Write-Host "Starting LaravelCpp development server on http://${HostName}:${Port}" -ForegroundColor Cyan
Write-Host "Press Ctrl+C to stop. Rebuild and restart after changing C++ code." -ForegroundColor Yellow
& "$PSScriptRoot/$binary" artisan serve --host=$HostName --port=$Port
