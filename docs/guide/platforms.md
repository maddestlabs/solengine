---
title: Desktop, Web & Mobile
---

# Playing on Desktop, Web, Mobile & Terminal

SolEngine runs from the same pure-CPU C++20 game core across **Windows Native**, **Desktop Browsers (WebGPU / WebGL2)**, **SolLite (Ultra-Light Canvas 2D)**, **Mobile / Tablet PWAs**, and **Terminal (`soltui`)** — with full rule parity across {{GAMES_PLUS}} games.

---

## 1. Web Browser (Instant Play)

Visit **[solitaireengine.org](https://solitaireengine.org/)** to play immediately with zero installation.

- **WebGPU by default:** Modern Chrome, Edge, and WebGPU-enabled browsers run the full WebGPU compute + fragment shader pipeline.
- **Automatic WebGL2 Fallback:** Browsers without WebGPU, WASM SIMD, or Cross-Origin Isolation (such as Safari 15.2+, older iPads, or some Firefox/Linux setups) are automatically routed to the WebGL2 renderer with visual parity — including dynamic lighting, gobos, card stocks, shadows, and PostFX.
- **Force WebGL2 manually:** Append `?renderer=webgl` to any URL if you ever want to test or prefer WebGL2:
  ```text
  https://solitaireengine.org/?renderer=webgl
  ```

---

## 2. SolLite (Ultra-Light Web Edition — ~240 KB, 0% Idle CPU)

For older laptops, Chromebooks, low-power devices, or instant distraction-free play, **[SolLite](/sollite/index.html)** runs the exact same C++20 Eatscript + `SolitaireBoard` rule engine in a **~243 KB gzipped** WebAssembly + Canvas 2D package:

- **Zero GPU shader overhead:** Uses crisp high-DPI **SolPoly Jumbo** cards on a baked Minimal Elegant tabletop, and sleeps at **0% idle CPU/battery** whenever cards aren't moving.
- **No WebGPU, WebGL, or Cross-Origin Isolation required:** Runs smoothly on practically any browser or static host.
- **Procedural Clockwork Aviary Web Audio:** Built-in tactile card foley plus configurable conservatory ambience (tech-bird chirps, brass escapement gears, and distant miniature train).
- **{{GAMES_PLUS}} games on demand:** Only fetches the `.eats` file for the game you select (~18 KB average) — and powers the live interactive tables embedded at the top of every page in the [Game Library](/games/).
- **Seamless upgrade:** Click **Full SolEngine ↗** anytime to jump into the exact same game and seed with full procedural themes, dynamic lighting, gobos, and PostFX.

```powershell
# Build, report raw vs gzip sizes, and serve SolLite locally (default port 8082)
.\build-sollite.ps1
```

---

## 3. Mobile & Tablet (Web + Offline PWA)

SolEngine is built as a full **Progressive Web App (PWA)** that caches the engine and assets locally for smooth offline play:

- **iOS / iPadOS (Safari):** Open `solitaireengine.org` → tap **Share** → **Add to Home Screen**. Launches full-screen with safe-area support and offline caching.
- **Android (Chrome / Edge):** Open `solitaireengine.org` → tap the menu (**⋮**) → **Install app** / **Add to Home screen**.
- **Thumb-Friendly Tips:**
  - Drag the **Settings orb (`S`)** to snap the Clockwork Toolbar to whichever corner or edge feels most comfortable.
  - Tap **Resize (`⤢`)** to switch the toolbar between `Compact`, `Regular`, and `Large`.
  - Use **Felt Swipe Gestures** (Swipe Left = Undo, Right = Redo, Up = Auto-Play, Down = Hint) so you rarely need to reach for small buttons.

---

## 4. Windows Native Desktop

The native Windows client runs directly on hardware WebGPU (`wgpu-native`) and `miniaudio` with zero browser overhead and instant drag-and-drop support for local `.eats` files.

You can also override any engine setting from the command line when launching the desktop binary:

```powershell
# List all available setting keys and current values
.\build\Release\solengine.exe --list-settings

# Launch with specific settings overridden
.\build\Release\solengine.exe --game freecell --seed 42 --set card_wear=2 --set table_tint=emerald
```

If you are building from source on Windows, see the build instructions in the [project README](../../README.md#building).

---

## 5. Terminal Edition (`soltui` — Zero GPU / Zero Audio, SSH-Ready)

For ultra-low battery draw, remote SSH sessions, or pure keyboard/terminal play, **`soltui`** runs the full Eatscript rule engine directly in your terminal with **zero GPU and zero audio dependencies**:

- **Full GUI-style mouse & keyboard play:** Hover, click-and-drag stacks with live legal-drop highlighting, double-click / right-click Smart Move, scroll wheel, and responsive live-resize centering.
- **Two card styles (`V`):** Crisp box-drawing cards (`♠ ♥ ♦ ♣`) or Unicode Playing Cards (`🂡`).
- **Move Command Palette (`M` / `Ctrl+K` / `:`):** Identical shorthand (`mjc`, `m10d`) and natural-language move parser as the desktop GUI.

```powershell
.\build-tui.ps1
.\build-tui.ps1 -Game freecell -Seed 2
.\build-tui.ps1 -Game pyramid -Deck unicode
```

---

## Shareable Direct Links

You can bookmark or share direct links to specific games or custom creations:

| Link Pattern | What It Does |
| :--- | :--- |
| `https://solitaireengine.org/?game=freecell` | Opens straight into FreeCell in full SolEngine (works with any Game ID from the [Game Library](/games/)) |
| `https://solitaireengine.org/docs/sollite/?game=freecell` | Opens FreeCell in ultra-light **SolLite** (~240 KB, ideal for low-power devices) |
| `https://solitaireengine.org/?gist=<GIST_ID>` | Loads a custom deck, game, theme, or full bundle from a GitHub Gist |
| `https://solitaireengine.org/?gist=<GIST_ID>&game=<id>` | Loads a Gist bundle and launches a specific game inside it |
