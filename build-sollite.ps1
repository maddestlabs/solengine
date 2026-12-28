<#
.SYNOPSIS
    Automated WebAssembly build & local dev-server script for SolLite.

.DESCRIPTION
    Configures and compiles SolLite (pure-CPU Eatscript + SolitaireBoard WASM core +
    Minimal Elegant Canvas 2D renderer + Clockwork Aviary Web Audio) using Emscripten,
    prints a Raw vs Gzip wire-transfer payload analysis for all required files, and
    starts a local HTTP server and opens the default browser (unless -NoServe is passed).

.PARAMETER Clean
    Cleans previous build-sollite artifacts before configuring.

.PARAMETER NoServe
    Compiles and reports payload sizes only; skips starting the local server and browser launch.

.PARAMETER Serve
    Explicitly starts the local server (enabled by default unless -NoServe is passed).

.PARAMETER Port
    Port for the local server (default: 8082).

.EXAMPLE
    .\build-sollite.ps1
    .\build-sollite.ps1 -NoServe
    .\build-sollite.ps1 -Clean -Port 8085
#>

[CmdletBinding()]
param (
    [switch]$Clean,
    [switch]$NoServe,
    [switch]$Serve,
    [int]$Port = 8082
)

$ErrorActionPreference = "Stop"

$rootDir = $PSScriptRoot
if (-not $rootDir) { $rootDir = Get-Location }
Set-Location $rootDir

Write-Host "============================================================" -ForegroundColor Cyan
Write-Host "  SolLite — Ultra-Lightweight WebAssembly Build Pipeline    " -ForegroundColor Cyan
Write-Host "============================================================" -ForegroundColor Cyan

function Stop-ExistingSolLiteServer {
    param([int]$TargetPort = 8082)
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
        $serveProcesses = Get-CimInstance Win32_Process -Filter "CommandLine LIKE '%build-sollite%serve.py%'" -ErrorAction SilentlyContinue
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
    Stop-ExistingSolLiteServer -TargetPort $Port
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

# Ensure Ninja (from pip/python user Scripts) is in PATH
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
# STEP 2: Configure & Build SolLite WASM Target
# ------------------------------------------------------------------
$buildDir = Join-Path $rootDir "build-sollite"

if ($Clean -and (Test-Path $buildDir)) {
    Write-Host "`n[*] Cleaning previous SolLite build directory ('$buildDir')..." -ForegroundColor Yellow
    Remove-Item -Recurse -Force $buildDir
}

if (-not (Test-Path $buildDir)) {
    New-Item -ItemType Directory -Path $buildDir | Out-Null
}

$buildNinjaPath = Join-Path $buildDir "build.ninja"
Write-Host "`n[*] STEP 2: Configuring SolLite CMake with Emscripten..." -ForegroundColor Yellow
if ($Clean -or -not (Test-Path $buildNinjaPath)) {
    emcmake cmake -S sollite -B build-sollite -G Ninja -DCMAKE_BUILD_TYPE=Release
    if ($LASTEXITCODE -ne 0) {
        Write-Error "CMake configuration failed."
        exit $LASTEXITCODE
    }
} else {
    Write-Host "    Existing build-sollite/build.ninja found; skipping redundant reconfigure (use -Clean to force)." -ForegroundColor Gray
}

Write-Host "`n[*] STEP 3: Compiling sollite.wasm..." -ForegroundColor Yellow
$sw = [System.Diagnostics.Stopwatch]::StartNew()
cmake --build build-sollite --target sollite --config Release
if ($LASTEXITCODE -ne 0) {
    Write-Error "Compilation failed."
    exit $LASTEXITCODE
}
$sw.Stop()
Write-Host ("`n[+] Build successful in {0:N2}s!" -f $sw.Elapsed.TotalSeconds) -ForegroundColor Green

# ------------------------------------------------------------------
# STEP 3b: Sync Web Shell & Lazy-Loaded Games
# ------------------------------------------------------------------
Write-Host "`n[*] STEP 3b: Packaging web shell and lazy-loaded .eats games..." -ForegroundColor Yellow
Copy-Item -Path (Join-Path $rootDir "sollite\web\*") -Destination $buildDir -Recurse -Force

$gamesSrc = Join-Path $rootDir "games"
$gamesDest = Join-Path $buildDir "games"
if (-not (Test-Path $gamesDest)) {
    New-Item -ItemType Directory -Path $gamesDest | Out-Null
}
$srcGameFiles = Get-ChildItem -Path $gamesSrc -File | Where-Object { $_.Extension -eq ".eats" -or $_.Extension -eq ".json" }
$srcGameNames = @($srcGameFiles | ForEach-Object { $_.Name })
Get-ChildItem -Path $gamesDest -File | Where-Object { $srcGameNames -notcontains $_.Name } | ForEach-Object {
    Remove-Item -Path $_.FullName -Force
}
foreach ($gf in $srcGameFiles) {
    Copy-Item -Path $gf.FullName -Destination (Join-Path $gamesDest $gf.Name) -Force
}

# Stage clean runtime bundle into docs/public/sollite/ for VitePress interactive game embeds
$docsPublicSolLite = Join-Path $rootDir "docs\public\sollite"
$docsGamesDest = Join-Path $docsPublicSolLite "games"
if (-not (Test-Path $docsGamesDest)) {
    New-Item -ItemType Directory -Path $docsGamesDest -Force | Out-Null
}
$runtimeFiles = @("sollite.wasm", "sollite.js", "index.html", "styles.css", "app.js", "renderer.js", "audio.js")
foreach ($rf in $runtimeFiles) {
    $srcRf = Join-Path $buildDir $rf
    if (Test-Path $srcRf) {
        Copy-Item -Path $srcRf -Destination (Join-Path $docsPublicSolLite $rf) -Force
    }
}
Get-ChildItem -Path $docsGamesDest -File | Where-Object { $srcGameNames -notcontains $_.Name } | ForEach-Object {
    Remove-Item -Path $_.FullName -Force
}
foreach ($gf in $srcGameFiles) {
    Copy-Item -Path $gf.FullName -Destination (Join-Path $docsGamesDest $gf.Name) -Force
}
Write-Host "    [+] Staged SolLite runtime into docs/public/sollite/ for VitePress embeds" -ForegroundColor Green

# ------------------------------------------------------------------
# Payload Analysis (Raw vs Gzip Wire Transfer)
# ------------------------------------------------------------------
function Get-GzipSize {
    param([string]$FilePath)
    $rawBuffer = [System.IO.File]::ReadAllBytes($FilePath)
    $ms = New-Object System.IO.MemoryStream
    $gz = New-Object System.IO.Compression.GZipStream($ms, [System.IO.Compression.CompressionLevel]::Optimal)
    $gz.Write($rawBuffer, 0, $rawBuffer.Length)
    $gz.Close()
    $len = $ms.ToArray().Length
    $ms.Close()
    return $len
}

function Format-ByteSize {
    param([long]$Bytes)
    if ($Bytes -ge 1MB) { return ("{0:N2} MB" -f ($Bytes / 1MB)) }
    return ("{0:N1} KB" -f ($Bytes / 1KB))
}

Write-Host "`n========================================================================================" -ForegroundColor Cyan
Write-Host "  SolLite Web Payload Analysis (Raw vs Gzip Wire Footprint)                             " -ForegroundColor Cyan
Write-Host "========================================================================================" -ForegroundColor Cyan
Write-Host ("  {0,-20} {1,10} {2,12} {3,7}   {4}" -f "FILE", "RAW", "GZIP WIRE", "SAVED", "ROLE") -ForegroundColor DarkCyan
Write-Host "  --------------------------------------------------------------------------------------" -ForegroundColor Gray

$coreArtifacts = @(
    @{ Rel = "sollite.wasm";        Desc = "Eatscript + SolitaireBoard WASM Core" },
    @{ Rel = "sollite.js";          Desc = "Emscripten Modular JS Glue" },
    @{ Rel = "index.html";          Desc = "Minimal Elegant HTML Shell" },
    @{ Rel = "styles.css";          Desc = "Responsive Parchment/Glass CSS" },
    @{ Rel = "app.js";              Desc = "App Controller & Zero-Idle Loop" },
    @{ Rel = "renderer.js";         Desc = "Minimal Elegant Canvas 2D Renderer" },
    @{ Rel = "audio.js";            Desc = "Clockwork Aviary Procedural Web Audio" },
    @{ Rel = "games\manifest.json"; Desc = "289-Game Catalog Index (Async)" }
)

$totalRaw = 0L
$totalWire = 0L
$shellRaw = 0L
$shellWire = 0L

foreach ($item in $coreArtifacts) {
    $p = Join-Path $buildDir $item.Rel
    if (Test-Path $p) {
        $rawBytes = (Get-Item $p).Length
        $wireBytes = Get-GzipSize -FilePath $p
        $totalRaw += $rawBytes
        $totalWire += $wireBytes
        if ($item.Rel -ne "games\manifest.json") {
            $shellRaw += $rawBytes
            $shellWire += $wireBytes
        }

        $savedPct = if ($rawBytes -gt 0) { [math]::Round((1.0 - ($wireBytes / $rawBytes)) * 100.0, 1) } else { 0.0 }
        Write-Host ("  {0,-20} {1,10} {2,12} -{3,4}%   {4}" -f $item.Rel, (Format-ByteSize $rawBytes), (Format-ByteSize $wireBytes), $savedPct, $item.Desc) -ForegroundColor Gray
    }
}

Write-Host "  --------------------------------------------------------------------------------------" -ForegroundColor Gray
$shellSaved = if ($shellRaw -gt 0) { [math]::Round((1.0 - ($shellWire / $shellRaw)) * 100.0, 1) } else { 0.0 }
$totSaved = if ($totalRaw -gt 0) { [math]::Round((1.0 - ($totalWire / $totalRaw)) * 100.0, 1) } else { 0.0 }
Write-Host ("  {0,-20} {1,10} {2,12} -{3,4}%   {4}" -f "INITIAL SHELL", (Format-ByteSize $shellRaw), (Format-ByteSize $shellWire), $shellSaved, "Required for instant Klondike play") -ForegroundColor Green
Write-Host ("  {0,-20} {1,10} {2,12} -{3,4}%   {4}" -f "WITH MANIFEST", (Format-ByteSize $totalRaw), (Format-ByteSize $totalWire), $totSaved, "Full initial + 289-game browser") -ForegroundColor Cyan

# Summarize on-demand .eats files
$eatsFiles = Get-ChildItem -Path $gamesDest -Filter "*.eats" -File
if ($eatsFiles.Count -gt 0) {
    $eatsRaw = ($eatsFiles | Measure-Object Length -Sum).Sum
    $avgRaw = [long]($eatsRaw / $eatsFiles.Count)
    Write-Host ("  {0,-20} {1,10} {2,12}         {3}" -f "games/*.eats (lazy)", (Format-ByteSize $eatsRaw), ("~{0} avg" -f (Format-ByteSize $avgRaw)), ("$($eatsFiles.Count) files fetched only when selected")) -ForegroundColor DarkGray
}
Write-Host "========================================================================================`n" -ForegroundColor Cyan

# ------------------------------------------------------------------
# STEP 4: Local Dev Server & Browser Launch
# ------------------------------------------------------------------
if (-not $NoServe) {
    Write-Host "[*] STEP 4: Starting local HTTP server on port $Port..." -ForegroundColor Yellow
    Write-Host "    [+] SolLite URL: http://localhost:$Port/index.html" -ForegroundColor Green
    Write-Host "    Press Ctrl+C to stop the server.`n" -ForegroundColor Gray

    $serverScript = @"
import os, http.server, socketserver

web_dir = r'$buildDir'
if os.path.exists(web_dir):
    os.chdir(web_dir)

class SolLiteHandler(http.server.SimpleHTTPRequestHandler):
    extensions_map = {
        **http.server.SimpleHTTPRequestHandler.extensions_map,
        '.wasm': 'application/wasm',
        '.js':   'application/javascript; charset=utf-8',
        '.mjs':  'application/javascript; charset=utf-8',
        '.css':  'text/css; charset=utf-8',
        '.json': 'application/json; charset=utf-8',
        '.eats': 'text/plain; charset=utf-8',
    }
    def end_headers(self):
        self.send_header('Cache-Control', 'no-cache')
        super().end_headers()

socketserver.TCPServer.allow_reuse_address = True
with socketserver.TCPServer(('', $Port), SolLiteHandler) as httpd:
    print('Serving SolLite on http://localhost:$Port/index.html ...', flush=True)
    while True:
        try:
            httpd.serve_forever()
        except KeyboardInterrupt:
            break
        except Exception:
            pass
"@

    $serverScriptPath = Join-Path $buildDir "serve.py"
    Set-Content -Path $serverScriptPath -Value $serverScript -Encoding UTF8

    Write-Host "[*] Opening browser to http://localhost:$Port/index.html..." -ForegroundColor Cyan
    Start-Process "http://localhost:$Port/index.html"
    python $serverScriptPath
} else {
    Write-Host "[*] Build completed. Server launch skipped (-NoServe specified)." -ForegroundColor Gray
}
