<#
.SYNOPSIS
    Automated WebAssembly & WebGPU build script for Solitaire Engine.

.DESCRIPTION
    Configures and compiles Solitaire Engine into WebAssembly + WebGPU (WGSL) using Emscripten.
    Optionally serves the built application locally with required COOP/COEP HTTP headers.

.PARAMETER Clean
    Cleans previous web build artifacts before configuring.

.PARAMETER NoServe
    Compiles only, skips starting the local dev server and browser launch.

.PARAMETER Serve
    Explicitly starts the local server.

.PARAMETER Port
    Port for the local server (default: 8080).

.PARAMETER BootstrapEmsdk
    Automatically activates Emscripten SDK if not found in PATH.

.EXAMPLE
    .\build-web.ps1
    .\build-web.ps1 -NoServe
    .\build-web.ps1 -Port 9000
#>

[CmdletBinding()]
param (
    [switch]$Clean,
    [switch]$NoServe,
    [switch]$Serve,
    [int]$Port = 8080,
    [switch]$BootstrapEmsdk,
    [switch]$SkipWebGL
)

$ErrorActionPreference = "Stop"

$rootDir = $PSScriptRoot
if (-not $rootDir) {
    $rootDir = Get-Location
}
Set-Location $rootDir

Write-Host "============================================================" -ForegroundColor Cyan
Write-Host "  Solitaire Engine WebAssembly & WebGPU Build Pipeline   " -ForegroundColor Cyan
Write-Host "============================================================" -ForegroundColor Cyan

function Stop-ExistingWebServer {
    param([int]$TargetPort = 8080)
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
        $serveProcesses = Get-CimInstance Win32_Process -Filter "CommandLine LIKE '%serve.py%'" -ErrorAction SilentlyContinue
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
    # Check parent or sibling emsdk installations (e.g. in eatsbits)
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
# STEP 2: Configure & Build Web Target
# ------------------------------------------------------------------
$buildDir = Join-Path $rootDir "build-web"

if ($Clean -and (Test-Path $buildDir)) {
    Write-Host "`n[*] Cleaning previous web build directory ('$buildDir')..." -ForegroundColor Yellow
    Remove-Item -Recurse -Force $buildDir
}

Write-Host "`n[*] STEP 2: Configuring CMake with Emscripten..." -ForegroundColor Yellow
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

emcmake cmake -B build-web -S . -G Ninja -DCMAKE_BUILD_TYPE=Release
if ($LASTEXITCODE -ne 0) {
    Write-Error "CMake configuration failed."
    exit $LASTEXITCODE
}

Write-Host "`n[*] STEP 3: Compiling solengine_web (WebGPU + WASM)..." -ForegroundColor Yellow
cmake --build build-web --target solengine_web --config Release
if ($LASTEXITCODE -ne 0) {
    Write-Error "Compilation failed."
    exit $LASTEXITCODE
}

Write-Host "`n[+] Build successful!" -ForegroundColor Green

# Pre-compress heavy web payloads (.wasm, .data) for GitHub Pages / static hosts;
# web/index.html streams these via native DecompressionStream('gzip') with automatic fallback.
function Compress-WebArtifact {
    param([string]$FilePath)
    if (-not (Test-Path $FilePath)) { return }
    $gzPath = "$FilePath.gz"
    $inStream = [System.IO.File]::OpenRead($FilePath)
    try {
        $outStream = [System.IO.File]::Create($gzPath)
        try {
            $gzip = New-Object System.IO.Compression.GZipStream($outStream, [System.IO.Compression.CompressionLevel]::Optimal)
            try {
                $inStream.CopyTo($gzip)
            } finally {
                $gzip.Dispose()
            }
        } finally {
            $outStream.Dispose()
        }
    } finally {
        $inStream.Dispose()
    }
    $rawLen = (Get-Item $FilePath).Length
    $gzLen = (Get-Item $gzPath).Length
    $pct = if ($rawLen -gt 0) { [Math]::Round(($gzLen / $rawLen) * 100, 1) } else { 0 }
    Write-Host ("    [Gzip] {0}.gz ({1:N0} -> {2:N0} bytes, {3}%)" -f (Split-Path $FilePath -Leaf), $rawLen, $gzLen, $pct) -ForegroundColor Cyan
}

Compress-WebArtifact -FilePath (Join-Path $buildDir "solengine.wasm")
Compress-WebArtifact -FilePath (Join-Path $buildDir "solengine.data")

# Bundle WebGL2 fallback under build-web/webgl/ for automatic non-WebGPU browser fallback
if (-not $SkipWebGL) {
    $webglScript = Join-Path $rootDir "build-webgl.ps1"
    if (Test-Path $webglScript) {
        Write-Host "`n[*] STEP 3b: Building & staging WebGL2 fallback (build-web/webgl/)..." -ForegroundColor Yellow
        if ($Clean) {
            & $webglScript -Clean -NoServe
        } else {
            & $webglScript -NoServe
        }
        if ($LASTEXITCODE -ne 0) {
            Write-Warning "WebGL2 fallback build failed; continuing with WebGPU-only build."
        } else {
            $webglBuildDir = Join-Path $rootDir "build-webgl"
            $webglDestDir = Join-Path $buildDir "webgl"
            if (-not (Test-Path $webglDestDir)) {
                New-Item -ItemType Directory -Path $webglDestDir -Force | Out-Null
            }
            $webglFiles = @(
                "index.html", "solengine.html", "solengine.js", "solengine.wasm", "solengine.data",
                "manifest.json", "app_icon.png", "apple-touch-icon.png", "favicon.ico",
                "icon-192.png", "icon-512.png", "icon-192-maskable.png", "icon-512-maskable.png",
                "solengine_logo.svg"
            )
            foreach ($wf in $webglFiles) {
                $srcWf = Join-Path $webglBuildDir $wf
                if (Test-Path $srcWf) {
                    Copy-Item -Path $srcWf -Destination (Join-Path $webglDestDir $wf) -Force
                }
            }
            Write-Host "    [+] Staged WebGL2 fallback at build-web/webgl/ (auto-activated when WebGPU is unavailable)" -ForegroundColor Green
        }
    }
}

# Sync *.eats assets to build-web/ and web/ (removing stale files so deleted assets don't linger)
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
$staticWebDir = Join-Path $rootDir "web"
foreach ($dirName in $assetDirs) {
    $srcPath = Join-Path $rootDir $dirName
    Sync-WebAssetDir -SourceDir $srcPath -DestDir (Join-Path $buildDir $dirName)
    if (Test-Path $staticWebDir) {
        Sync-WebAssetDir -SourceDir $srcPath -DestDir (Join-Path $staticWebDir $dirName)
    }
}

# Sync lazy-loaded tracker music (/music -> build-web/music & web/music) and generate manifest.json
function Sync-WebMusicDir {
    param(
        [string]$SourceDir,
        [string]$DestDir
    )
    if (-not (Test-Path $SourceDir)) { return }
    if (Test-Path $DestDir) {
        Remove-Item -Path $DestDir -Recurse -Force
    }
    New-Item -ItemType Directory -Path $DestDir -Force | Out-Null

    $trackerExts = @(".mod", ".xm", ".it", ".s3m")
    $manifestEntries = New-Object System.Collections.ArrayList
    $seenIds = @{}

    $allFiles = Get-ChildItem -Path $SourceDir -Recurse -File | Sort-Object FullName
    foreach ($file in $allFiles) {
        $ext = $file.Extension.ToLowerInvariant()
        $isTracker = $trackerExts -contains $ext
        $isNotice = ($ext -eq ".copyright") -or ($file.Name -eq "COPYING") -or ($file.Name -eq "LICENSE")
        if (-not $isTracker -and -not $isNotice) { continue }

        $relPath = $file.FullName.Substring($SourceDir.Length).TrimStart('\', '/')
        $destFile = Join-Path $DestDir $relPath
        $destParent = Split-Path -Parent $destFile
        if (-not (Test-Path $destParent)) {
            New-Item -ItemType Directory -Path $destParent -Force | Out-Null
        }
        Copy-Item -Path $file.FullName -Destination $destFile -Force

        if ($isTracker) {
            $stem = [System.IO.Path]::GetFileNameWithoutExtension($file.Name)
            $id = ($stem.ToLowerInvariant() -replace '[^a-z0-9]+', '_').Trim('_')
            if ([string]::IsNullOrEmpty($id) -or $id -eq "off") { $id = "track_$id" }
            if ($seenIds.ContainsKey($id)) { continue }
            $seenIds[$id] = $true

            $words = ($stem -replace '[_-]+', ' ').Trim() -split '\s+'
            $prettyName = ($words | ForEach-Object {
                if ($_.Length -gt 0) { $_.Substring(0,1).ToUpperInvariant() + $_.Substring(1) } else { "" }
            }) -join ' '

            $urlRel = $relPath -replace '\\', '/'
            $sourceLabel = if ($urlRel -like "pysol/*") { "PySolFC" } else { "Local" }
            [void]$manifestEntries.Add([ordered]@{
                id     = $id
                name   = $prettyName
                url    = "./music/$urlRel"
                source = $sourceLabel
            })
        }
    }

    $manifestJson = if ($manifestEntries.Count -eq 0) {
        "[]"
    } elseif ($manifestEntries.Count -eq 1) {
        "[" + ($manifestEntries[0] | ConvertTo-Json -Depth 3) + "]"
    } else {
        $manifestEntries | ConvertTo-Json -Depth 3
    }
    Set-Content -Path (Join-Path $DestDir "manifest.json") -Value $manifestJson -Encoding UTF8
}

$musicSrcPath = Join-Path $rootDir "music"
if (Test-Path $musicSrcPath) {
    Sync-WebMusicDir -SourceDir $musicSrcPath -DestDir (Join-Path $buildDir "music")
    if (Test-Path $staticWebDir) {
        Sync-WebMusicDir -SourceDir $musicSrcPath -DestDir (Join-Path $staticWebDir "music")
    }
    Write-Host "    [+] Synced lazy-loaded tracker music & manifest.json from /music" -ForegroundColor Green
}

# ------------------------------------------------------------------
# Payload Analysis (Raw vs Gzip Wire Transfer)
# ------------------------------------------------------------------
Write-Host "`n========================================================================================" -ForegroundColor Cyan
Write-Host "  Solitaire Engine Web Payload Analysis (Wire Footprint)                              " -ForegroundColor Cyan
Write-Host "========================================================================================" -ForegroundColor Cyan

$webArtifacts = @(
    @{ Name = "solengine.wasm"; Desc = "WebAssembly Core Binary" },
    @{ Name = "solengine.data"; Desc = "Preloaded Core Assets (*.eats across asset folders)" },
    @{ Name = "solengine.js";   Desc = "Emscripten JS Runtime Bridge" },
    @{ Name = "index.html";        Desc = "WebGPU Entry & PWA Host" },
    @{ Name = "sw.js";             Desc = "Offline PWA Service Worker (COOP/COEP)" },
    @{ Name = "manifest.json";     Desc = "Web App Manifest" }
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

        Write-Host ("  {0,-18} {1,10} {2,12} -{3,4}%   {4,-40}" -f $item.Name, $rawStr, $wireStr, $savedPct, $item.Desc) -ForegroundColor Gray
    }
}

Write-Host "  --------------------------------------------------------------------------------------" -ForegroundColor Gray
$totRawStr = if ($totalRaw -ge 1MB) { "{0:N2} MB" -f ($totalRaw / 1MB) } else { "{0:N1} KB" -f ($totalRaw / 1KB) }
$totWireStr = if ($totalWire -ge 1MB) { "{0:N2} MB" -f ($totalWire / 1MB) } else { "{0:N1} KB" -f ($totalWire / 1KB) }
$totSavedPct = if ($totalRaw -gt 0) { [math]::Round((1.0 - ($totalWire / $totalRaw)) * 100.0, 1) } else { 0.0 }
Write-Host ("  {0,-18} {1,10} {2,12} -{3,4}%   {4,-40}" -f "TOTAL PAYLOAD", $totRawStr, $totWireStr, $totSavedPct, "CDN Wire Transfer Footprint") -ForegroundColor Green
Write-Host "========================================================================================`n" -ForegroundColor Cyan

# ------------------------------------------------------------------
# STEP 4: Local Dev Server with COOP / COEP Headers (Optional)
# ------------------------------------------------------------------
if (-not $NoServe) {
    Write-Host "`n[*] STEP 4: Starting local HTTP server on port $Port..." -ForegroundColor Yellow
    Write-Host "    Serving headers for SharedArrayBuffer & WebGPU:" -ForegroundColor Gray
    Write-Host "      Cross-Origin-Opener-Policy: same-origin" -ForegroundColor Gray
    Write-Host "      Cross-Origin-Embedder-Policy: require-corp" -ForegroundColor Gray
    Write-Host "`n    [+] SolEngine Web: http://localhost:$Port/index.html" -ForegroundColor Green

    $serverScript = @"
import sys, os, http.server, socketserver

web_dir = r'$buildDir'
if os.path.exists(web_dir):
    os.chdir(web_dir)

class CustomHandler(http.server.SimpleHTTPRequestHandler):
    def end_headers(self):
        self.send_header('Cross-Origin-Opener-Policy', 'same-origin')
        self.send_header('Cross-Origin-Embedder-Policy', 'require-corp')
        super().end_headers()

Handler = CustomHandler
socketserver.TCPServer.allow_reuse_address = True
with socketserver.TCPServer(('', $Port), Handler) as httpd:
    print('Serving HTTP on 0.0.0.0 port $Port with COOP/COEP headers...', flush=True)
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

