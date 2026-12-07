---
title: Desktop, Web & Mobile
---

# Playing on Desktop, Web & Mobile

SolEngine runs from the same C++20 core across **Windows Native**, **Desktop Browsers**, and **Mobile / Tablet PWAs** — with full visual parity across lighting, shadows, card stocks, and audio.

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

## 2. Mobile & Tablet (Web + Offline PWA)

SolEngine is built as a full **Progressive Web App (PWA)** that caches the engine and assets locally for smooth offline play:

- **iOS / iPadOS (Safari):** Open `solitaireengine.org` → tap **Share** → **Add to Home Screen**. Launches full-screen with safe-area support and offline caching.
- **Android (Chrome / Edge):** Open `solitaireengine.org` → tap the menu (**⋮**) → **Install app** / **Add to Home screen**.
- **Thumb-Friendly Tips:**
  - Drag the **Settings orb (`S`)** to snap the Clockwork Toolbar to whichever corner or edge feels most comfortable.
  - Tap **Resize (`⤢`)** to switch the toolbar between `Compact`, `Regular`, and `Large`.
  - Use **Felt Swipe Gestures** (Swipe Left = Undo, Right = Redo, Up = Auto-Play, Down = Hint) so you rarely need to reach for small buttons.

---

## 3. Windows Native Desktop

The native Windows client runs directly on hardware WebGPU (`wgpu-native`) and `miniaudio` with zero browser overhead and instant drag-and-drop support for local `.eats` files.

If you are building from source on Windows, see the build instructions in the [project README](../../README.md#building).

---

## Shareable Direct Links

You can bookmark or share direct links to specific games or custom creations:

| Link Pattern | What It Does |
| :--- | :--- |
| `https://solitaireengine.org/?game=freecell` | Opens straight into FreeCell (works with any Game ID from the [Game Library](/games/)) |
| `https://solitaireengine.org/?gist=<GIST_ID>` | Loads a custom deck, game, theme, or full bundle from a GitHub Gist |
| `https://solitaireengine.org/?gist=<GIST_ID>&game=<id>` | Loads a Gist bundle and launches a specific game inside it |
