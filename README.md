# SolEngine

> **Procedural Solitaire Sandbox** - delve into an endless array of solitaire classics and new twists on vintage mechanics and themes. Then craft your own solitaire tabletops, decks, sounds, games and even full game series with easy scripting through a robust, pythonic API. Or just let AI do all the work.

[![AI: Gemini](https://img.shields.io/badge/AI-Gemini-8E75B2?style=flat-square&logo=googlegemini&logoColor=white)](https://gemini.google.com/)
[![Standard: C++20](https://img.shields.io/badge/C%2B%2B-20-00599C?style=flat-square&logo=c%2B%2B)](https://isocpp.org/)
[![Graphics: WebGPU](https://img.shields.io/badge/Graphics-WebGPU-red?style=flat-square)](https://webgpu.org/)
[![Audio: miniaudio](https://img.shields.io/badge/Audio-miniaudio-orange?style=flat-square)](https://github.com/mackron/miniaudio)
[![Docs](https://img.shields.io/badge/Docs-solitaireengine.org-2ea44f?style=flat-square&logo=vitepress&logoColor=white)](https://solitaireengine.org/docs)
[![License: GPL v3](https://img.shields.io/badge/License-GPLv3-blue.svg?style=flat-square)](https://github.com/maddestlabs/solengine/blob/main/LICENSE.md)

![SolEngine - Klondike with default settings](docs/screenshots/klondike-lighting.jpg)

---

**SolEngine** is an ode to solitaire classics like *Hardwood Solitaire III*, scholarly bundled collections like Pretty Good Solitaire and the boundless monolith of *PySol*, remixed through modern GPU sorcery. To minimize runtime, SolEngine leans heavily into procedural generation and desperately wants to draw everything in code but still supports static vector and bitmap assets.

Play instantly in your browser:  
👉 **[Launch SolEngine](https://solitaireengine.org/)** *(Full WebGPU / WebGL2 Edition)*  
👉 **[Launch SolLite](https://solitaireengine.org/docs/sollite/)** *(Ultra-Light ~400 KB Edition — ideal for older PCs, Chromebooks & mobile)*

Play a specific game:  
👉 **[Play Freecell](https://solitaireengine.org?game=freecell)**

Create your own deck, game, background and more. Post it on GitHub Gist and see it instantly:
`https://solitaireengine.org?gist=gist_id`

For example:  
👉 **[Launch with RevK decks](https://solitaireengine.org?gist=fb45d94be327ddcfe4111c77c05b2b84)**

Explore the guides, game catalog, and Eatscript API:  
📖 **[Read the Documentation](https://solitaireengine.org/docs)**

---

## Features

For Players:
- **600+ Games:** Massive collection baked in for easy access to historical and modern games.
- **One-Tap Smart Moves:** Select any card or substack and single-click to immediately route it to Foundations or Tableau columns.
- **Auto-solver / Auto-play:** Toggleable 'Solvable' mode guarantees solvable games. Use Auto-play to learn new games, move through history and easily finish games. Or use its screensaver feature to set your device to blissful gameplay scenes.
- **Soothing environments:** Realistic shadows and configurable environmental lighting coupled with synthesized audio depicting real world settings provide a relaxing backdrop for gameplay.

For Developers:
- **Command Palette:** Full keyboard accessibility with CTRL/CMD-K access to everything.
- **Runs Everywhere:** Run it on the web, natively or in the terminal with a CLI version.
- **Extensible:** Create your own Eatscript code to extend the game to infinity.

| Custom Eatscript & Custom Deck (`Scoundrel`) | Interactive Help & Zone Highlighting (`Spider 1 Suit`) |
| :---: | :---: |
| ![Scoundrel with custom deck](docs/screenshots/scoundrel-custom-deck.jpg) | ![Spider with Interactive Help & Odds Sidebar](docs/screenshots/spider-help-sidebar.jpg) |

## Scripting
SolEngine is built around **Eatscript**: a Pythonic scripting dialect with access to everything from visuals and audio to gameplay mechanics and layouts.

Craft your own game rules, tabletop shaders, decks, sound packs, ambience, post-FX, presets, and multi-game series via unified `.eats` scripts (`sol.define_game`, `sol.define_theme`, `sol.define_deck`, `sol.define_ambience`, `sol.define_sound_pack`, `sol.define_postfx`, `sol.define_preset`, `sol.define_series`). Share a single bundled `.eats` file or a multi-file GitHub Gist live on the web via `?gist=<GIST_ID>`. See the [SolEngine Documentation](https://solitaireengine.org/docs) for guides and API references, or [docs/eats-v2-revamp.md](docs/eats-v2-revamp.md) for the `.eats` format specification.

---

## Building

### 1. Desktop (Windows Native)

Compile and launch the native desktop application using PowerShell:

```powershell
# Build and immediately launch interactive desktop client
.\build.ps1

# Compile only without launching (safe for CI / agent environments)
.\build.ps1 -NoRun -NoLaunch

# Generate a headless snapshot preview of the table
.\build.ps1 -RenderPreview
```

### 2. Web (WebAssembly & WebGPU with Automatic WebGL2 Fallback)

Compile into WebAssembly using Emscripten and host locally. The standard web build automatically bundles the WebGL2 fallback under `build-web/webgl/` and seamlessly redirects browsers without WebGPU, WASM SIMD, or COOP/COEP support (such as Safari 15.2+, older iPads, or Firefox/Linux setups) with full visual parity - including lighting, gobos, card stocks, shadows, backdrop blur, and PostFX shaders.

```powershell
# Compile WebGPU + WebGL2 fallback bundles and start local dev server
.\build-web.ps1

# Compile only without launching the local web server
.\build-web.ps1 -NoServe

# Skip building the WebGL2 fallback for faster WebGPU-only iteration
.\build-web.ps1 -SkipWebGL

# Serve on a custom port
.\build-web.ps1 -Port 9000
```

You can also force WebGL2 mode on any WebGPU-capable browser by appending `?renderer=webgl` to the URL.

### 3. Standalone WebGL2 Build (Older Hardware / No COOP-COEP)

Build and serve the standalone single-threaded WebGL2 (OpenGL ES 3.0) target directly (omits WASM SIMD and SharedArrayBuffer requirements for Safari 15.2+ / iPadOS 15.2+ and plain HTTP LAN hosting):

```powershell
# Compile standalone WebGL2 bundle and start local HTTP server (default port 8081)
.\build-webgl.ps1

# Compile only without launching the local web server
.\build-webgl.ps1 -NoServe

# Force a clean reconfigure and serve on a custom port
.\build-webgl.ps1 -Clean -Port 8081
```

### 4. SolLite (`build-sollite.ps1` — Ultra-Light Web Edition, ~400 KB Gzip)

A hyper-focused, zero-GPU-shader web build designed for older or lower-powered PCs, Chromebooks, mobile browsers, and embedded documentation tables. It compiles **only** the pure-CPU C++20 Eatscript + `SolitaireBoard` core to WebAssembly (`~400 KB` gzip) paired with a native Canvas 2D **SolPoly Jumbo** / **Minimal Elegant** renderer (**0% idle CPU**), procedural **Clockwork Aviary** Web Audio, and lazy-loaded `.eats` games (~18 KB avg) — with **zero** WebGPU, WebGL, or COOP/COEP header requirements:

```powershell
# Compile SolLite, report raw vs gzip wire sizes, stage into docs/public/sollite/, and open locally (port 8082)
.\build-sollite.ps1

# Compile and report payload sizes only (skip local server)
.\build-sollite.ps1 -NoServe

# Clean rebuild on a custom port
.\build-sollite.ps1 -Clean -Port 8085
```

URL options: `?game=<id>&seed=<n>` launches directly into any of the 600+ games; `?embed=1&instant=1` activates the compact bottom-dock embed mode with Live Demo attract playback and instant click-to-play takeover (used across the VitePress Game Encyclopedia).

### 5. Terminal Edition (`soltui` — Pure-CPU, Zero GPU / No Audio)

Play 600+ SolEngine games directly in your terminal (or over SSH) with full GUI-style mouse drag-and-drop, responsive live-resize centering, Move Command Palette (`mjc`, `m10d`, `"move jack of clubs"`), and Box-Drawing (`♠ ♥ ♦ ♣`) or Unicode Playing Card (`🂡`) decks — zero GPU and zero audio device dependencies for ultra-low footprint and battery draw:

```powershell
# Build and launch the interactive terminal client
.\build-tui.ps1

# Launch a specific game, seed, or deck style
.\build-tui.ps1 -Game freecell -Seed 2
.\build-tui.ps1 -Game pyramid -Deck unicode

# Compile only without launching, or list all discovered games
.\build-tui.ps1 -NoRun -NoLaunch
.\build-tui.ps1 -List
```

---

## Table Controls & Keybindings

### Mouse, Touch & Gestures
| Action | Control |
| :--- | :--- |
| **Pick & Drag** | **Left Click + Drag** a card or face-up substack |
| **Smart Move** | **Single Tap / Click** (≤ 6 px drag) or **Right Click** on a card to auto-route it |
| **Deal Stock** | **Left Click** on the stock pile (or recycle waste) |
| **Open Settings** | **Right Click** on empty felt |
| **Felt Swipe Gestures** | **Swipe Left** = Undo, **Swipe Right** = Redo, **Swipe Up** = Auto-Play, **Swipe Down** = Hint |
| **Move Clockwork Toolbar** | **Drag** the Settings orb (`S`) to snap the toolbar to any corner or switch horizontal/vertical flow |
| **Play Options Menu** | **Right Click** or **Hold** the New Game (`▶`) button |
| **Toolbar Scale & Config** | **Tap** Resize (`⤢`) to cycle size (`Compact` / `Regular` / `Large`); **Right Click** or **Hold** to toggle toolbar buttons |
| **Scroll Lists & Help** | **Mouse Wheel** or **Drag** inside Game Browser, Settings, and Help & Rules |
| **Load Custom Script** | **Drag & Drop** a `.eats` file onto the window |

### Gameplay & Auto-Play Keys
| Action | Key |
| :--- | :--- |
| **New Deal** | **`N`** |
| **Guaranteed Solvable Deal** | **`Shift + N`** |
| **Restart Current Deal** | **`R`** |
| **Undo / Redo** | **`Z`** / **`Y`** (also **`Ctrl + Z`** / **`Ctrl + Y`**) |
| **Hint** | **`H`** (highlights recommended next move) |
| **Toggle Auto-Play** | **`A`**, **`Space`**, or **`P`** (starts or pauses/resumes Auto-Play) |
| **Auto-Play Step Back / Forward** | **`[`** / **`]`** |
| **Cycle Auto-Play Speed** | **`F`** |
| **Help & Rules Sidebar** | **`F1`** |
| **Statistics & Graphs** | **`F2`** (win rates, streaks, progression charts, Top-10 records & clickable seed replay) |
| **Toggle HUD / Info Card** | **`I`** |
| **Close Overlay / Stop Auto-Play / Open Settings** | **`Esc`** (closes open dialog/popover or stops Auto-Play; opens Settings on a clean board) |

### Menus, Move Palette & Scene Hotkeys
| Action | Key |
| :--- | :--- |
| **Command & Move Palette** | **`Ctrl + K`** or **`Ctrl + P`** (fuzzy-search actions, games, themes, decks, live board moves, and **all engine settings** with inline visual sliders, searchable option pickers & Reset to Default; `Tab` filters category, `Shift + Enter` keeps open) |
| **Quick Move Palette** | **`M`** (opens the translucent Command Palette pre-filled with `m` — type shorthand like `mjc`, `m10d`, `mjc qh`, `mjc f`, `m3 7`, or natural language like `move jack of clubs`, `where is as`, `draw`) |
| **Game Browser** | **`G`** (`Up`/`Down` to select, `Enter` to launch, `Backspace` to edit search, `Esc` to close; switch between **Classic** 5-game live showcase and **Library** full searchable catalog with Inventor & Skill filters) |
| **Settings Dialog** | **`O`** or **`Esc`** (`Tab` to switch tabs, `Enter` to apply, `Esc` to cancel) |
| **Deal Seed Dialog** | **`Shift + 3`** (`#`) (`Ctrl+C` / `Ctrl+V` to copy/paste seed, `Enter` to deal) |
| **Quick-Switch Variants** | **`1`** Klondike (Draw 1), **`2`** Klondike (Draw 3), **`3`** FreeCell, **`4`**–**`6`** Spider (1/2/4 Suits), **`7`** Golf |
| **Cycle Table Theme / Deck** | **`T`** (Table Theme) / **`D`** (Card Deck) |
| **Cycle Card Conditioning** | **`W`** (Wear), **`S`** (Card Stock), **`C`** (Corners), **`J`** (Organic Placement Jitter) |
| **Cycle Lighting Preset** | **`L`** |
| **Toggle Fullscreen** | **`F11`** or **`Alt + Enter`** |
| **Capture Docs Screenshot (Windows)** | **`F12`** (resizes to `1080×720` and saves `<game>-screenshot.jpg` to `docs/screenshots/`) |

---

## Acknowledgments

SolEngine is designed and documented in close collaboration with **[Google Gemini](https://gemini.google.com/)** and **[Google Antigravity](https://antigravity.google/)** - instrumental across the C++20 engine core, WebGPU/WebGL2 shaders, procedural art and foley pipelines, Eatscript game authoring, solver tuning, and the game encyclopedia.

---

## Third-Party Libraries & Credits

SolEngine keeps its dependency footprint intentionally minimal and builds on these open-source projects:

- **[GLFW 3.4](https://www.glfw.org/)** ([GitHub](https://github.com/glfw/glfw)) — Desktop windowing, input, and surface creation *(zlib/libpng)*
- **[wgpu-native](https://github.com/gfx-rs/wgpu-native)** ([wgpu.rs](https://wgpu.rs/)) — Native desktop WebGPU backend *(MIT / Apache-2.0)*
- **[Emscripten](https://emscripten.org/)** & **[emdawnwebgpu (Dawn)](https://dawn.googlesource.com/dawn)** — WebAssembly toolchain and WebGPU port for browser builds *(MIT / NCSA & BSD-3-Clause)*
- **[miniaudio](https://miniaud.io/)** ([GitHub](https://github.com/mackron/miniaudio)) — Cross-platform audio playback & device I/O *(Public Domain / MIT-0)*
- **[libxmp-lite](https://xmp.sourceforge.net/)** ([GitHub](https://github.com/libxmp/libxmp)) — Tracker music playback (`.mod`, `.xm`, `.it`, `.s3m`) *(MIT)*
- **[Kanti TTS (Kanti Tiny)](https://github.com/kantiai/kanti-tts)** — Ultra-compact (~254 KB) offline C99 text-to-speech engine for opt-in Show Me walkthrough & Help Drawer voice narration *(Apache-2.0; CMUdict lexicon BSD-2-Clause)*
- **[stb_image](https://github.com/nothings/stb)** — Image decoding and zlib/deflate decompression *(Public Domain / MIT)*
- **[Terminus Font](https://terminus-font.sourceforge.net/)** ([Terminus TTF](https://files.ax86.net/terminus-ttf/)) — Embedded pre-baked monospace UI bitmap font atlases *(SIL OFL 1.1)*
- **[Public Domain Complete Playing Card Deck (SVG)](https://commons.wikimedia.org/wiki/File:Public_domain_complete_playing_card_deck.svg)** — Revamped baseline vector playing card deck powering SolEngine's core card artwork *(Public Domain)*
- **[PySol / PySolFC Classic Tracker Soundtrack](https://pysolfc.sourceforge.io/)** by **Carl Larsson ([Nightbeat on The Mod Archive](https://modarchive.org/index.php?request=search&query=Nightbeat&submit=Find&search_type=artist))** — 5 classic tracker background music modules (`Astral Dreams`, `Bye For Now`, `Past and Future`, `Ranger Song`, `Subsequential`) *(GNU GPL)*

See [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) for full copyright notices and license texts.

---

## License

SolEngine is published under a **Split-License Model**:

* **Engine & Source Code:** Free Software released under the [GNU General Public License v3.0 (GPLv3)](LICENSE.md).
* **Trademarks:** *SolEngine*, *Solitaire Engine*, are proprietary trademarks of Maddest Labs.
