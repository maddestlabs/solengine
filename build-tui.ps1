<#
.SYNOPSIS
    Build and launch script for SolEngine Terminal Edition (soltui).
#>

[CmdletBinding()]
param (
    [switch]$Clean,
    [ValidateSet("Release", "Debug", "RelWithDebInfo")]
    [string]$Config = "Release",
    [string]$Game = "",
    [uint32]$Seed = 0,
    [ValidateSet("box", "unicode")]
    [string]$Deck = "box",
    [switch]$MinSize,
    [switch]$List,
    [switch]$NoRun,
    [switch]$NoLaunch
)

$ErrorActionPreference = "Stop"
Set-Location $PSScriptRoot

$buildTimer = [System.Diagnostics.Stopwatch]::StartNew()

Write-Host "==========================================================================================" -ForegroundColor Cyan
Write-Host "  SolEngine Terminal Edition (soltui) -- Pure-CPU Headless TUI Build Script" -ForegroundColor Cyan
Write-Host "==========================================================================================" -ForegroundColor Cyan

$buildDir = if ($MinSize) { "build-tui" } else { "build" }

if ($Clean -and (Test-Path $buildDir)) {
    Write-Host "[SolTUI] Cleaning $buildDir directory..." -ForegroundColor Yellow
    Remove-Item -Recurse -Force $buildDir
}

$runningTui = Get-Process -Name "soltui" -ErrorAction SilentlyContinue
if ($runningTui) {
    Write-Host "[SolTUI] Stopping running soltui instance to allow binary overwrite..." -ForegroundColor Yellow
    $runningTui | Stop-Process -Force -ErrorAction SilentlyContinue
    Start-Sleep -Milliseconds 200
}

$manifestScript = Join-Path $PSScriptRoot "tools\generate_games_manifest.py"
if (Test-Path $manifestScript) {
    Write-Host "[SolTUI] Regenerating games/manifest.json..." -ForegroundColor Yellow
    python $manifestScript
    if ($LASTEXITCODE -ne 0) { throw "Failed to generate games/manifest.json." }
}

$cmakeArgs = @("-B", $buildDir, "-S", ".", "-DBUILD_TESTING=OFF")
if ($MinSize) {
    Write-Host "[SolTUI] Size-optimized build enabled (SOLENGINE_MIN_SIZE=ON -> /O1 /Os /GL /LTCG)..." -ForegroundColor Yellow
    $cmakeArgs += "-DSOLENGINE_MIN_SIZE=ON"
}
cmake @cmakeArgs
if ($LASTEXITCODE -ne 0) { throw "CMake configuration failed." }

cmake --build $buildDir --config $Config --target soltui --parallel
if ($LASTEXITCODE -ne 0) { throw "CMake build failed." }

$exeDir = Join-Path $PSScriptRoot "$buildDir\$Config"
if (-not (Test-Path (Join-Path $exeDir "soltui.exe"))) {
    $exeDir = Join-Path $PSScriptRoot $buildDir
}
$exePath = Join-Path $exeDir "soltui.exe"

# Ensure games/ beside soltui.exe stays synced even when CMake skips re-linking soltui.exe
$srcGamesDir = Join-Path $PSScriptRoot "games"
$dstGamesDir = Join-Path $exeDir "games"
if (Test-Path $srcGamesDir) {
    if (-not (Test-Path $dstGamesDir)) {
        New-Item -ItemType Directory -Path $dstGamesDir -Force | Out-Null
    }
    Copy-Item -Path (Join-Path $srcGamesDir "*") -Destination $dstGamesDir -Recurse -Force
    $syncedManifest = Join-Path $dstGamesDir "manifest.json"
    if (Test-Path $syncedManifest) {
        try {
            $m = Get-Content $syncedManifest -Raw | ConvertFrom-Json
            Write-Host ("[SolTUI] Synced {0} games to {1}" -f $m.count, $dstGamesDir) -ForegroundColor Green
        } catch {
            Write-Host ("[SolTUI] Synced games catalog to {0}" -f $dstGamesDir) -ForegroundColor Green
        }
    }
}

$buildTimer.Stop()
$elapsed = $buildTimer.Elapsed
$formattedTime = "{0:D2}m {1:D2}.{2:D3}s" -f $elapsed.Minutes, $elapsed.Seconds, $elapsed.Milliseconds
$totalSec = [Math]::Round($elapsed.TotalSeconds, 2)

Write-Host ("[SolTUI] Built successfully in {0} ({1}s): {2}" -f $formattedTime, $totalSec, $exePath) -ForegroundColor Green

if (Test-Path $exePath) {
    $exeItem = Get-Item $exePath
    $sizeKB = [Math]::Round($exeItem.Length / 1KB, 1)
    Write-Host ("[SolTUI] Binary Size: {0} KB" -f $sizeKB) -ForegroundColor Magenta
}

if (-not $NoRun -and -not $NoLaunch) {
    $runArgs = @()
    if ($List) {
        $runArgs += "--list"
    } else {
        if ($Game -ne "") { $runArgs += @("--game", $Game) }
        if ($Seed -gt 0)  { $runArgs += @("--seed", "$Seed") }
        if ($Deck -ne "box") { $runArgs += @("--deck", $Deck) }
    }
    Write-Host ("[SolTUI] Launching {0} {1}" -f $exePath, ($runArgs -join " ")) -ForegroundColor Cyan
    & $exePath @runArgs
}
