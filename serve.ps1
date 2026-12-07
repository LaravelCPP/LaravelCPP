param(
    [string]$HostName = "127.0.0.1",
    [int]$Port = 8000
)

$ErrorActionPreference = "Stop"
Set-Location -LiteralPath $PSScriptRoot

& "$PSScriptRoot\build.ps1"

Write-Host ""
Write-Host "Starting LaravelCpp development server on http://${HostName}:${Port}" -ForegroundColor Cyan
Write-Host "Press Ctrl+C to stop. Rebuild and restart after changing C++ code." -ForegroundColor Yellow
& "$PSScriptRoot\laravelcpp.exe" artisan serve --host=$HostName --port=$Port
