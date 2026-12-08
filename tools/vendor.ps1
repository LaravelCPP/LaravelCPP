param([switch]$Force)

$ErrorActionPreference = "Stop"
Set-Location -LiteralPath (Join-Path $PSScriptRoot "..")

# Cross-platform cache root: LOCALAPPDATA on Windows, XDG_CACHE_HOME or ~/.cache elsewhere.
function Get-CacheBase {
    if ($env:LOCALAPPDATA) { return $env:LOCALAPPDATA }
    if ($env:XDG_CACHE_HOME) { return $env:XDG_CACHE_HOME }
    return Join-Path $HOME ".cache"
}

if ($Force) {
    $cacheRoot = Join-Path (Get-CacheBase) "laravelcpp/registry"
    if (Test-Path -LiteralPath $cacheRoot) { Remove-Item -LiteralPath $cacheRoot -Recurse -Force }
}

function Read-Manifest([string]$path) {
    if (-not (Test-Path -LiteralPath $path)) { throw "Manifest not found: $path" }
    return Get-Content -LiteralPath $path -Raw | ConvertFrom-Json
}

function Get-Sha256([string]$path) {
    return (Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash.ToLowerInvariant()
}

function Resolve-Token([string]$configured) {
    if ($configured) { return $configured }
    if ($env:GITHUB_TOKEN) { return $env:GITHUB_TOKEN }
    try { return (& gh auth token 2>$null) } catch { return $null }
}

function Get-CacheRoot {
    $cacheRoot = Join-Path (Get-CacheBase) "laravelcpp/registry"
    New-Item -ItemType Directory -Path $cacheRoot -Force | Out-Null
    return $cacheRoot
}

function Expand-ArchiveSafely([string]$archive, [string]$destination) {
    if (Test-Path -LiteralPath $destination) { Remove-Item -LiteralPath $destination -Recurse -Force }
    New-Item -ItemType Directory -Path $destination -Force | Out-Null
    Expand-Archive -LiteralPath $archive -DestinationPath $destination -Force
}

function Get-PublicRegistry([object]$repository) {
    $base = $repository.url.TrimEnd("/")
    $cacheRoot = Get-CacheRoot
    $key = ($base -replace '[^A-Za-z0-9]+', '-').Trim('-')

    $indexFile = Join-Path $cacheRoot "$key.packages.json"
    try {
        Write-Host "Fetching package index from $base ..." -ForegroundColor Cyan
        Invoke-WebRequest -Uri "$base/packages.json" -OutFile $indexFile
    } catch {
        return $null
    }

    if ($repository.sha256) {
        $actual = Get-Sha256 $indexFile
        if ($actual -ne $repository.sha256.ToLowerInvariant()) {
            throw "packages.json checksum mismatch: expected $($repository.sha256), got $actual"
        }
    }

    $secret = if ($repository.secret) { $repository.secret } else { $env:LARAVELCPP_REGISTRY_SECRET }
    if ($secret) {
        $sigFile = Join-Path $cacheRoot "$key.packages.json.sig"
        Invoke-WebRequest -Uri "$base/packages.json.sig" -OutFile $sigFile
        $expected = (Get-Content -LiteralPath $sigFile -Raw).Trim().ToLowerInvariant()
        $hmac = New-Object System.Security.Cryptography.HMACSHA256
        $hmac.Key = [System.Text.Encoding]::UTF8.GetBytes($secret)
        $payload = [System.IO.File]::ReadAllBytes($indexFile)
        $actual = [System.Convert]::ToHexString($hmac.ComputeHash($payload)).ToLowerInvariant()
        if ($actual -ne $expected) { throw "packages.json signature mismatch (HMAC-SHA256)" }
        Remove-Item -LiteralPath $sigFile -Force
    }

    $index = Get-Content -LiteralPath $indexFile -Raw | ConvertFrom-Json
    $cache = Join-Path $cacheRoot $key
    $marker = Join-Path $cache ".index-sha256"
    $indexHash = Get-Sha256 $indexFile
    $cachedHash = if (Test-Path -LiteralPath $marker) { Get-Content -LiteralPath $marker -Raw } else { "" }

    if ($cachedHash -ne $indexHash) {
        if (Test-Path -LiteralPath $cache) { Remove-Item -LiteralPath $cache -Recurse -Force }
        New-Item -ItemType Directory -Path $cache -Force | Out-Null

        foreach ($name in $index.packages.PSObject.Properties.Name) {
            $entry = $index.packages.$name
            $archive = Join-Path $cacheRoot ($key + "-" + ($name -replace '/', '-') + ".zip")
            Write-Host "  download $name $($entry.version)" -ForegroundColor DarkGray
            Invoke-WebRequest -Uri "$base/$($entry.dist)" -OutFile $archive
            $actual = Get-Sha256 $archive
            if ($actual -ne $entry.sha256.ToLowerInvariant()) {
                throw "Checksum mismatch for ${name}: expected $($entry.sha256), got $actual"
            }
            $target = Join-Path (Join-Path $cache ($name.Split('/')[0])) ($name.Split('/')[1])
            Expand-ArchiveSafely $archive $target
            Remove-Item -LiteralPath $archive -Force
        }
        Set-Content -LiteralPath $marker -Value $indexHash -NoNewline
    }

    Copy-Item -LiteralPath $indexFile -Destination (Join-Path $cache "packages.json") -Force
    return $cache
}

function Get-GitHubRegistry([object]$repository) {
    $slug = $repository.url
    if ($slug -match '^https?://') { $slug = ($slug -replace '^https?://[^/]+/', '') -replace '\.git$', '' }
    $ref = if ($repository.ref) { $repository.ref } else { "main" }
    $cacheRoot = Get-CacheRoot
    $cache = Join-Path $cacheRoot (($slug -replace '/', '-') + "-" + $ref)

    if (Test-Path -LiteralPath (Join-Path $cache "packages.json")) { return $cache }

    $archive = Join-Path $cacheRoot (($slug -replace '/', '-') + "-" + $ref + ".zip")
    $url = "https://api.github.com/repos/$slug/zipball/$ref"
    $token = Resolve-Token $repository.token

    Write-Host "Fetching package registry from $slug@$ref (token required for private) ..." -ForegroundColor Cyan
    $headers = @{ "Accept" = "application/vnd.github+json" }
    if ($token) { $headers["Authorization"] = "token $token" }
    Invoke-WebRequest -Uri $url -Headers $headers -OutFile $archive

    $extract = Join-Path $cacheRoot (($slug -replace '/', '-') + "-" + $ref + "-extract")
    Expand-ArchiveSafely $archive $extract
    $inner = Get-ChildItem -LiteralPath $extract -Directory | Select-Object -First 1
    if (Test-Path -LiteralPath $cache) { Remove-Item -LiteralPath $cache -Recurse -Force }
    Move-Item -LiteralPath $inner.FullName -Destination $cache
    Remove-Item -LiteralPath $extract -Recurse -Force
    Remove-Item -LiteralPath $archive -Force
    return $cache
}

function Find-Package([string]$name, [string]$registry) {
    $local = Join-Path (Get-Location) (Join-Path "packages" $name)
    if (Test-Path -LiteralPath (Join-Path $local "package.json")) {
        return @{ path = $local; manifest = (Read-Manifest (Join-Path $local "package.json")) }
    }

    if ($registry) {
        foreach ($candidate in @("packages.json", "")) {
            $indexPath = if ($candidate) { Join-Path $registry $candidate } else { Join-Path $registry "packages.json" }
            if (-not (Test-Path -LiteralPath $indexPath)) { continue }
            $index = Read-Manifest $indexPath
            $entry = $index.packages.$name
            if (-not $entry) { continue }
            $path = if ($entry.path) { Join-Path $registry $entry.path } else { Join-Path $registry $name }
            return @{ path = $path; manifest = (Read-Manifest (Join-Path $path "package.json")) }
        }
    }

    throw "Package [$name] not found locally or in the configured registry."
}

$root = Read-Manifest "laravelcpp.json"
$vendor = Join-Path (Get-Location) "vendor"

$registry = $null
$repositories = @($root.repositories) | Where-Object { $_ }
foreach ($repository in $repositories) {
    if ($repository.type -eq "url") {
        $registry = Get-PublicRegistry $repository
        if ($registry) { break }
    } elseif ($repository.type -eq "github" -or $repository.type -eq "vcs") {
        $registry = Get-GitHubRegistry $repository
        break
    }
}

$resolved = [ordered]@{}
$queue = New-Object System.Collections.Queue
foreach ($name in $root.require.PSObject.Properties.Name) { $queue.Enqueue($name) }

while ($queue.Count -gt 0) {
    $name = $queue.Dequeue()
    if ($resolved.Contains($name)) { continue }

    $package = Find-Package $name $registry
    $resolved[$name] = $package

    if ($package.manifest.require) {
        foreach ($dependency in $package.manifest.require.PSObject.Properties.Name) {
            if (-not $resolved.Contains($dependency)) { $queue.Enqueue($dependency) }
        }
    }
}

if (Test-Path -LiteralPath $vendor) { Remove-Item -LiteralPath $vendor -Recurse -Force }
New-Item -ItemType Directory -Path $vendor | Out-Null

$includeDirectories = New-Object System.Collections.Generic.List[string]
$headers = New-Object System.Collections.Generic.List[string]

foreach ($name in $resolved.Keys) {
    $destination = Join-Path $vendor $name
    New-Item -ItemType Directory -Path $destination -Force | Out-Null
    Get-ChildItem -LiteralPath $resolved[$name].path -Force | ForEach-Object {
        Copy-Item -LiteralPath $_.FullName -Destination $destination -Recurse -Force
    }
    $includeDirectories.Add("vendor/$name")

    Get-ChildItem -LiteralPath $destination -Recurse -Filter *.h | ForEach-Object {
        $relative = [System.IO.Path]::GetRelativePath((Join-Path (Get-Location) "vendor"), $_.FullName)
        $headers.Add(($relative -replace '\\', '/'))
    }
}

$autoload = Join-Path $vendor "autoload.h"
$lines = @("#pragma once", "// Generated by tools/vendor.ps1 - do not edit.", "")
foreach ($header in ($headers | Sort-Object)) { $lines += "#include `"$header`"" }
Set-Content -LiteralPath $autoload -Value $lines

$cmake = Join-Path $vendor "packages.cmake"
$cmakeLines = @("# Generated by tools/vendor.ps1 - do not edit.", "set(LARAVELCPP_PACKAGE_INCLUDES")
foreach ($directory in $includeDirectories) { $cmakeLines += "    `"`${CMAKE_CURRENT_SOURCE_DIR}/$directory`"" }
$cmakeLines += ")"
Set-Content -LiteralPath $cmake -Value $cmakeLines

Write-Host ("Resolved {0} package(s): {1}" -f $resolved.Count, ($resolved.Keys -join ", ")) -ForegroundColor Green
