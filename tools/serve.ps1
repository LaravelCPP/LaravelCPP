# Cross-platform serve (Windows/Linux/macOS) — build then run the dev server.
# Lives in tools/ (kept out of the project root).
param(
    [string]$HostName = "127.0.0.1",
    [int]$Port = 8000,
    [switch]$SkipBuild
)

$ErrorActionPreference = "Stop"
$project = Split-Path -Parent $PSScriptRoot
Set-Location -LiteralPath $project

$onWindows = $IsWindows -or ($env:OS -eq "Windows_NT")
$binary = if ($onWindows) { ".\bin\laravelcpp.exe" } else { "./bin/laravelcpp" }

if (-not $SkipBuild) {
    & "$PSScriptRoot/build.ps1"
}

Write-Host ""
Write-Host "Starting LaravelCpp development server on http://${HostName}:${Port}" -ForegroundColor Cyan
Write-Host "Press Ctrl+C to stop. Rebuild and restart after changing C++ code." -ForegroundColor Yellow
# CWD is the project root (Set-Location above); binary lives in bin/.
& $binary artisan serve --host=$HostName --port=$Port
