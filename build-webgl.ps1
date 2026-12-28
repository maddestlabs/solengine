<#
.SYNOPSIS
    Automated WebAssembly & WebGL2 legacy web build script for Solitaire Engine.

.DESCRIPTION
    Configures and compiles Solitaire Engine into a standalone WebAssembly + WebGL2 (OpenGL ES 3.0)
    build using Emscripten without modifying the native or WebGPU build pipelines.
    Targets older browsers and iPadOS 15.2+ / Safari 15.2+ without requiring WebGPU, WASM SIMD,
    or SharedArrayBuffer / COOP-COEP headers.

.PARAMETER Clean
    Cleans previous build-webgl artifacts before configuring.

.PARAMETER NoServe
    Compiles only, skips starting the local dev server and browser launch.

.PARAMETER Serve
    Explicitly starts the local server.

.PARAMETER Port
    Port for the local server (default: 8081).

.PARAMETER BootstrapEmsdk
    Automatically activates Emscripten SDK if not found in PATH.

.EXAMPLE
    .\build-webgl.ps1
    .\build-webgl.ps1 -NoServe
    .\build-webgl.ps1 -Port 8081
#>

[CmdletBinding()]
param (
    [switch]$Clean,
    [switch]$NoServe,
    [switch]$Serve,
    [int]$Port = 8081,
    [switch]$BootstrapEmsdk
)

$ErrorActionPreference = "Stop"

$rootDir = $PSScriptRoot
if (-not $rootDir) {
    $rootDir = Get-Location
}
Set-Location $rootDir

Write-Host "============================================================" -ForegroundColor Cyan
Write-Host "  Solitaire Engine WebAssembly & WebGL2 Build Pipeline      " -ForegroundColor Cyan
Write-Host "============================================================" -ForegroundColor Cyan

function Stop-ExistingWebServer {
    param([int]$TargetPort = 8081)
    $found = $false
    try {
        $connections = Get-NetTCPConnection -LocalPort $TargetPort -ErrorAction SilentlyContinue
        if ($connections) {
            $pidsToKill = $connections | Select-Object -ExpandProperty OwningProcess -Unique | Where-Object { $_ -gt 0 -and $_ -ne $PID }
            foreach ($p in $pidsToKill) {
                Stop-Process -Id $p -Force -ErrorAction SilentlyContinue
                $found = $true
            }
        }
    } catch {}

    try {
        $serveProcesses = Get-CimInstance Win32_Process -Filter "CommandLine LIKE '%build-webgl%serve.py%'" -ErrorAction SilentlyContinue
        if ($serveProcesses) {
            foreach ($proc in $serveProcesses) {
                if ($proc.ProcessId -ne $PID) {
                    Stop-Process -Id $proc.ProcessId -Force -ErrorAction SilentlyContinue
                    $found = $true
                }
            }
        }
    } catch {}

    if ($found) {
        Start-Sleep -Milliseconds 300
    }
}

if (-not $NoServe) {
    Stop-ExistingWebServer -TargetPort $Port
}

# ------------------------------------------------------------------
# STEP 1: Verify Emscripten Toolchain
# ------------------------------------------------------------------
Write-Host "`n[*] STEP 1: Verifying Emscripten SDK environment..." -ForegroundColor Yellow

if (-not (Get-Command "emcc" -ErrorAction SilentlyContinue)) {
    $candidateEmsdk = @(
        (Join-Path $rootDir "emsdk"),
        "c:\git\eatsbeats\emsdk",
        "c:\git\eatsbits\emsdk",
        "$env:USERPROFILE\emsdk",
        "C:\emsdk"
    )
    foreach ($cand in $candidateEmsdk) {
        $envScript = Join-Path $cand "emsdk_env.ps1"
        if (Test-Path $envScript) {
            Write-Host "    Found EMSDK at '$cand'. Activating..." -ForegroundColor Gray
            & $envScript | Out-Null
            break
        }
    }
}

if (-not (Get-Command "emcc" -ErrorAction SilentlyContinue)) {
    Write-Error "Emscripten SDK (emcc/emcmake) not found in PATH or standard directories. Please install or activate EMSDK."
    exit 1
}

$emccVer = (emcc --version)[0]
Write-Host "    Found Emscripten: $emccVer" -ForegroundColor Green

# ------------------------------------------------------------------
# STEP 1b: Regenerate Lazy Game Manifest (games/manifest.json)
# ------------------------------------------------------------------
$manifestScript = Join-Path $rootDir "tools\generate_games_manifest.py"
if (Test-Path $manifestScript) {
    Write-Host "`n[*] STEP 1b: Regenerating games/manifest.json..." -ForegroundColor Yellow
    python $manifestScript
    if ($LASTEXITCODE -ne 0) {
        Write-Error "Failed to generate games/manifest.json."
        exit $LASTEXITCODE
    }
}

# ------------------------------------------------------------------
# STEP 2: Configure & Build Isolated WebGL2 Target
# ------------------------------------------------------------------
$buildDir = Join-Path $rootDir "build-webgl"

if ($Clean -and (Test-Path $buildDir)) {
    Write-Host "`n[*] Cleaning previous WebGL2 build directory ('$buildDir')..." -ForegroundColor Yellow
    Remove-Item -Recurse -Force $buildDir
}

Write-Host "`n[*] STEP 2: Configuring CMake (web-webgl) with Emscripten..." -ForegroundColor Yellow
if (-not (Test-Path $buildDir)) {
    New-Item -ItemType Directory -Path $buildDir | Out-Null
}

try {
    $ninjaDir = python -c "import ninja; print(ninja.BIN_DIR)" 2>$null
    if ($ninjaDir -and (Test-Path $ninjaDir)) {
        $env:PATH = "$ninjaDir;$env:PATH"
    }
    $userBase = python -m site --user-base 2>$null
    if ($userBase) {
        $userScripts = Join-Path $userBase "Scripts"
        if (Test-Path $userScripts) {
            $env:PATH = "$userScripts;$env:PATH"
        }
    }
} catch {}

$buildNinjaPath = Join-Path $buildDir "build.ninja"
if ($Clean -or -not (Test-Path $buildNinjaPath)) {
    Remove-Item -Path (Join-Path $buildDir ".ninja_log*") -Force -ErrorAction SilentlyContinue
    emcmake cmake -S web-webgl -B build-webgl -G Ninja -DCMAKE_BUILD_TYPE=Release
    if ($LASTEXITCODE -ne 0) {
        Write-Host "    [Retry] Clearing transient Ninja state files and retrying CMake configure..." -ForegroundColor Yellow
        Remove-Item -Path (Join-Path $buildDir ".ninja_log*") -Force -ErrorAction SilentlyContinue
        Remove-Item -Path (Join-Path $buildDir ".ninja_deps*") -Force -ErrorAction SilentlyContinue
        Start-Sleep -Milliseconds 300
        emcmake cmake -S web-webgl -B build-webgl -G Ninja -DCMAKE_BUILD_TYPE=Release
        if ($LASTEXITCODE -ne 0) {
            Write-Error "CMake configuration failed."
            exit $LASTEXITCODE
        }
    }
} else {
    Write-Host "    Existing build-webgl/build.ninja found; skipping redundant CMake reconfigure (use -Clean to force)." -ForegroundColor Gray
}

Write-Host "`n[*] STEP 3: Compiling solengine_webgl (WebGL2 + WASM)..." -ForegroundColor Yellow
$buildStopwatch = [System.Diagnostics.Stopwatch]::StartNew()
cmake --build build-webgl --target solengine_webgl --config Release
if ($LASTEXITCODE -ne 0) {
    Write-Error "Compilation failed."
    exit $LASTEXITCODE
}
$buildStopwatch.Stop()
$elapsedSec = [Math]::Round($buildStopwatch.Elapsed.TotalSeconds, 2)

Write-Host "`n[+] WebGL2 build successful in ${elapsedSec}s!" -ForegroundColor Green

$wasmPath = Join-Path $buildDir "solengine.wasm"
$dataPath = Join-Path $buildDir "solengine.data"
if (Test-Path $wasmPath) {
    $wasmBytes = (Get-Item $wasmPath).Length
    Write-Host ("    WASM Binary Size : {0:N2} MB ({1:N0} KB / {2:N0} bytes)" -f ($wasmBytes / 1MB), ($wasmBytes / 1KB), $wasmBytes) -ForegroundColor Cyan
}
if (Test-Path $dataPath) {
    $dataBytes = (Get-Item $dataPath).Length
    Write-Host ("    Asset Pack (.data): {0:N2} MB ({1:N0} KB / {2:N0} bytes)" -f ($dataBytes / 1MB), ($dataBytes / 1KB), $dataBytes) -ForegroundColor Cyan
}

# Sync *.eats and *.json assets into build-webgl/ only (do not touch build-web/ or web/)
function Sync-WebAssetDir {
    param(
        [string]$SourceDir,
        [string]$DestDir
    )
    if (-not (Test-Path $SourceDir)) { return }
    if (-not (Test-Path $DestDir)) {
        New-Item -ItemType Directory -Path $DestDir -Force | Out-Null
    }
    $sourceFiles = Get-ChildItem -Path $SourceDir -File | Where-Object { $_.Extension -eq ".eats" -or $_.Extension -eq ".json" }
    $sourceNames = @($sourceFiles | ForEach-Object { $_.Name })
    Get-ChildItem -Path $DestDir -File | Where-Object { $sourceNames -notcontains $_.Name } | ForEach-Object {
        Remove-Item -Path $_.FullName -Force
    }
    foreach ($file in $sourceFiles) {
        Copy-Item -Path $file.FullName -Destination (Join-Path $DestDir $file.Name) -Force
    }
}

$assetDirs = @("decks", "themes", "postfx", "games", "sounds", "ambience", "presets")
foreach ($dirName in $assetDirs) {
    $srcPath = Join-Path $rootDir $dirName
    Sync-WebAssetDir -SourceDir $srcPath -DestDir (Join-Path $buildDir $dirName)
}

# Sync lazy-loaded tracker music (/music -> build-webgl/music) and generate manifest.json
$musicSrcPath = Join-Path $rootDir "music"
if (Test-Path $musicSrcPath) {
    $musicDestDir = Join-Path $buildDir "music"
    if (Test-Path $musicDestDir) { Remove-Item -Path $musicDestDir -Recurse -Force }
    New-Item -ItemType Directory -Path $musicDestDir -Force | Out-Null
    $trackerExts = @(".mod", ".xm", ".it", ".s3m")
    $manifestEntries = New-Object System.Collections.ArrayList
    $seenIds = @{}
    foreach ($file in (Get-ChildItem -Path $musicSrcPath -Recurse -File | Sort-Object FullName)) {
        $ext = $file.Extension.ToLowerInvariant()
        $isTracker = $trackerExts -contains $ext
        $isNotice = ($ext -eq ".copyright") -or ($file.Name -eq "COPYING") -or ($file.Name -eq "LICENSE")
        if (-not $isTracker -and -not $isNotice) { continue }
        $relPath = $file.FullName.Substring($musicSrcPath.Length).TrimStart('\', '/')
        $destFile = Join-Path $musicDestDir $relPath
        $destParent = Split-Path -Parent $destFile
        if (-not (Test-Path $destParent)) { New-Item -ItemType Directory -Path $destParent -Force | Out-Null }
        Copy-Item -Path $file.FullName -Destination $destFile -Force
        if ($isTracker) {
            $stem = [System.IO.Path]::GetFileNameWithoutExtension($file.Name)
            $id = ($stem.ToLowerInvariant() -replace '[^a-z0-9]+', '_').Trim('_')
            if ([string]::IsNullOrEmpty($id) -or $id -eq "off") { $id = "track_$id" }
            if ($seenIds.ContainsKey($id)) { continue }
            $seenIds[$id] = $true
            $words = ($stem -replace '[_-]+', ' ').Trim() -split '\s+'
            $prettyName = ($words | ForEach-Object { if ($_.Length -gt 0) { $_.Substring(0,1).ToUpperInvariant() + $_.Substring(1) } else { "" } }) -join ' '
            $urlRel = $relPath -replace '\\', '/'
            $sourceLabel = if ($urlRel -like "pysol/*") { "PySolFC" } else { "Local" }
            [void]$manifestEntries.Add([ordered]@{ id = $id; name = $prettyName; url = "./music/$urlRel"; source = $sourceLabel })
        }
    }
    $manifestJson = if ($manifestEntries.Count -eq 0) { "[]" } elseif ($manifestEntries.Count -eq 1) { "[" + ($manifestEntries[0] | ConvertTo-Json -Depth 3) + "]" } else { $manifestEntries | ConvertTo-Json -Depth 3 }
    Set-Content -Path (Join-Path $musicDestDir "manifest.json") -Value $manifestJson -Encoding UTF8
}

# ------------------------------------------------------------------
# Payload Analysis (Raw vs Gzip Wire Transfer)
# ------------------------------------------------------------------
Write-Host "`n========================================================================================" -ForegroundColor Cyan
Write-Host "  Solitaire Engine WebGL2 Payload Analysis (Wire Footprint)                             " -ForegroundColor Cyan
Write-Host "========================================================================================" -ForegroundColor Cyan
Write-Host ("  {0,-18} {1,10} {2,12} {3,6}   {4,-50}" -f "ARTIFACT", "RAW SIZE", "GZIP SIZE", "SAVED", "DESCRIPTION") -ForegroundColor White
Write-Host "  --------------------------------------------------------------------------------------" -ForegroundColor Gray

$webArtifacts = @(
    @{ Name = "solengine.wasm"; Desc = "WebAssembly Core Binary (WebGL2, no SIMD/threads)" },
    @{ Name = "solengine.data"; Desc = "Preloaded Core Assets (*.eats across asset folders)" },
    @{ Name = "solengine.js";   Desc = "Emscripten JS Runtime Bridge" },
    @{ Name = "index.html";     Desc = "WebGL2 Entry & PWA Host" },
    @{ Name = "manifest.json";  Desc = "Web App Manifest" }
)

$totalRaw = 0
$totalWire = 0

foreach ($item in $webArtifacts) {
    $p = Join-Path $buildDir $item.Name
    if (Test-Path $p) {
        $rawBytes = (Get-Item $p).Length
        $totalRaw += $rawBytes

        $rawBuffer = [System.IO.File]::ReadAllBytes($p)
        $ms = New-Object System.IO.MemoryStream
        $gz = New-Object System.IO.Compression.GZipStream($ms, [System.IO.Compression.CompressionMode]::Compress)
        $gz.Write($rawBuffer, 0, $rawBuffer.Length)
        $gz.Close()
        $wireBytes = $ms.ToArray().Length
        $ms.Close()
        $totalWire += $wireBytes

        $savedPct = if ($rawBytes -gt 0) { [math]::Round((1.0 - ($wireBytes / $rawBytes)) * 100.0, 1) } else { 0.0 }
        $rawStr = if ($rawBytes -ge 1MB) { "{0:N2} MB" -f ($rawBytes / 1MB) } else { "{0:N1} KB" -f ($rawBytes / 1KB) }
        $wireStr = if ($wireBytes -ge 1MB) { "{0:N2} MB" -f ($wireBytes / 1MB) } else { "{0:N1} KB" -f ($wireBytes / 1KB) }

        Write-Host ("  {0,-18} {1,10} {2,12} -{3,4}%   {4,-50}" -f $item.Name, $rawStr, $wireStr, $savedPct, $item.Desc) -ForegroundColor Gray
    }
}

Write-Host "  --------------------------------------------------------------------------------------" -ForegroundColor Gray
$totRawStr = if ($totalRaw -ge 1MB) { "{0:N2} MB" -f ($totalRaw / 1MB) } else { "{0:N1} KB" -f ($totalRaw / 1KB) }
$totWireStr = if ($totalWire -ge 1MB) { "{0:N2} MB" -f ($totalWire / 1MB) } else { "{0:N1} KB" -f ($totalWire / 1KB) }
$totSavedPct = if ($totalRaw -gt 0) { [math]::Round((1.0 - ($totalWire / $totalRaw)) * 100.0, 1) } else { 0.0 }
Write-Host ("  {0,-18} {1,10} {2,12} -{3,4}%   {4,-50}" -f "TOTAL PAYLOAD", $totRawStr, $totWireStr, $totSavedPct, "CDN Wire Transfer Footprint") -ForegroundColor Green
Write-Host "========================================================================================`n" -ForegroundColor Cyan

# ------------------------------------------------------------------
# STEP 4: Local Dev Server (Optional)
# ------------------------------------------------------------------
if (-not $NoServe) {
    Write-Host "`n[*] STEP 4: Starting local HTTP server on port $Port..." -ForegroundColor Yellow
    Write-Host "`n    [+] SolEngine WebGL2: http://localhost:$Port/index.html" -ForegroundColor Green

    $serverScript = @"
import os, http.server, socketserver

web_dir = r'$buildDir'
if os.path.exists(web_dir):
    os.chdir(web_dir)

class WebGLHandler(http.server.SimpleHTTPRequestHandler):
    extensions_map = {
        **http.server.SimpleHTTPRequestHandler.extensions_map,
        '.wasm': 'application/wasm',
        '.js': 'application/javascript',
        '.mjs': 'application/javascript',
        '.json': 'application/json',
        '.svg': 'image/svg+xml',
        '.data': 'application/octet-stream',
    }

socketserver.TCPServer.allow_reuse_address = True
with socketserver.ThreadingTCPServer(('', $Port), WebGLHandler) as httpd:
    print('Serving WebGL2 HTTP on 0.0.0.0 port $Port...', flush=True)
    while True:
        try:
            httpd.serve_forever()
        except KeyboardInterrupt:
            break
        except Exception:
            pass
"@

    $serverScriptPath = Join-Path $buildDir "serve.py"
    Set-Content -Path $serverScriptPath -Value $serverScript

    Write-Host "`n[*] Opening browser to http://localhost:$Port/index.html..." -ForegroundColor Cyan
    Start-Process "http://localhost:$Port/index.html"
    python $serverScriptPath
} else {
    Write-Host "`n[*] Build completed. Server launch skipped (-NoServe specified)." -ForegroundColor Gray
}
