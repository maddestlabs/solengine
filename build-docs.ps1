<#
.SYNOPSIS
    Builds and previews the SolEngine VitePress documentation site locally.

.DESCRIPTION
    Installs docs dependencies if needed, runs the VitePress production build
    (including MiniSearch full-text indexing), starts the local preview server,
    and opens http://localhost:<Port>/docs/ in your default browser.

.PARAMETER Clean
    Removes docs/.vitepress/cache and docs/.vitepress/dist before building.

.PARAMETER Dev
    Starts the live hot-reload VitePress dev server instead of a production build.

.PARAMETER NoServe
    Compiles the production docs bundle only; skips starting the preview server.

.PARAMETER NoLaunch
    Starts the local server without automatically opening a browser tab.

.PARAMETER Port
    Port for the local server (default: 4173 for preview, 5173 for -Dev).

.EXAMPLE
    .\build-docs.ps1
    .\build-docs.ps1 -Dev
    .\build-docs.ps1 -NoServe
    .\build-docs.ps1 -Port 4200
#>

[CmdletBinding()]
param (
    [switch]$Clean,
    [switch]$Dev,
    [switch]$NoServe,
    [switch]$NoLaunch,
    [int]$Port = 0
)

$ErrorActionPreference = "Stop"

$rootDir = $PSScriptRoot
if (-not $rootDir) {
    $rootDir = Get-Location
}
$docsDir = Join-Path $rootDir "docs"
$syncScript = Join-Path $rootDir "tools\sync_docs.py"

if (-not (Test-Path (Join-Path $docsDir "package.json"))) {
    throw "Could not find docs/package.json under $rootDir"
}

if (Test-Path $syncScript) {
    $pythonCmd = Get-Command python -ErrorAction SilentlyContinue
    if ($pythonCmd) {
        Write-Host "[SolEngine Docs] Syncing generated game tree & checking docs drift..." -ForegroundColor Cyan
        & $pythonCmd.Source $syncScript
        if ($LASTEXITCODE -ne 0) {
            throw "tools/sync_docs.py failed with exit code $LASTEXITCODE"
        }
    }
}

if ($Port -le 0) {
    $Port = if ($Dev) { 5173 } else { 4173 }
}

Push-Location $docsDir
try {
    if ($Clean) {
        Write-Host "[SolEngine Docs] Cleaning VitePress cache and dist..." -ForegroundColor Cyan
        Remove-Item -Recurse -Force -ErrorAction SilentlyContinue ".vitepress/cache", ".vitepress/dist"
    }

    if (-not (Test-Path "node_modules")) {
        Write-Host "[SolEngine Docs] Installing dependencies..." -ForegroundColor Cyan
        & npm.cmd install
        if ($LASTEXITCODE -ne 0) {
            throw "npm install failed with exit code $LASTEXITCODE"
        }
    }

    $url = "http://localhost:$Port/docs/"

    if ($Dev) {
        Write-Host "[SolEngine Docs] Starting live dev server at $url" -ForegroundColor Green
        $devArgs = @("vitepress", "dev", ".", "--port", "$Port")
        if (-not $NoLaunch) {
            $devArgs += "--open"
        }
        & npx.cmd @devArgs
        return
    }

    Write-Host "[SolEngine Docs] Running production build..." -ForegroundColor Cyan
    & npm.cmd run docs:build
    if ($LASTEXITCODE -ne 0) {
        throw "VitePress production build failed with exit code $LASTEXITCODE"
    }

    if ($NoServe) {
        Write-Host "[SolEngine Docs] Production build complete (docs/.vitepress/dist)." -ForegroundColor Green
        return
    }

    Write-Host "[SolEngine Docs] Serving production build at $url (Ctrl+C to stop)" -ForegroundColor Green
    if (-not $NoLaunch) {
        Start-Job -ScriptBlock {
            param($targetUrl)
            Start-Sleep -Milliseconds 1200
            Start-Process $targetUrl
        } -ArgumentList $url | Out-Null
    }

    & npx.cmd vitepress preview . --port $Port
}
finally {
    Pop-Location
}
