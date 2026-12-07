---
title: Engine & Eatscript Overview
---

# Engine & Eatscript Reference

SolEngine is a **C++20 / WebGPU / WebGL2** procedural solitaire sandbox driven by **Eatscript** — a Pythonic scripting dialect with direct access to game rules, layouts, tabletop shaders, card artwork, synthesized foley, and ambience.

> **Looking for every function on one page?** Open the **[One-Page API Cheatsheet](/engine/cheatsheet)** — color-coded by subsystem, live-filterable, and click-to-copy.

## Subsystem Guides

| Guide | Covers |
| :--- | :--- |
| **[Packages, Presets & Gists](/engine/packages)** | All 11 `sol.define_*` constructors, `sol.define_preset`, and `?gist=` sharing |
| **[Games, Rules & Layouts](/engine/games)** | `sol.define_game`, `sol.define_series`, board queries/mutations, procedural layouts, HUD widgets & Help docs |
| **[Decks & Card Backs](/engine/decks)** | `sol.define_deck`, `sol.define_card_back`, `CardCanvas` (`ctx.*`), Baroque relief & metallic finishes |
| **[Themes, ProcTex & PostFX](/engine/themes)** | `sol.define_theme`, 34 `tex.*` procedural texture nodes, and `sol.define_postfx` WGSL/GLSL passes |
| **[Audio, Ambience & Music](/engine/audio)** | `sol.define_sound_pack` (`audio.*`), `sol.define_ambience`, `sol.define_music`, and `sol.define_playlist` |
| **[Eatscript Language & Stdlib](/engine/eatscript)** | Syntax, `math.*`, `string.*`, `eat.param`, determinism & solver safety |

👉 Also see the **[Eatscript v2 Unified Format Specification](../eats-v2-revamp.md)**.

---

## Core Engine Pipeline Specs

These deep-dive architecture specs live in the repository root and are being progressively integrated into this reference section:

| Pipeline | Scope | Document |
| :--- | :--- | :--- |
| **Game API & Interactive Help** | `sol.define_game`, zone callbacks, live help & odds sidebar | [GAME_API_AND_HELP_PIPELINE.md](../../GAME_API_AND_HELP_PIPELINE.md) |
| **Deck & Card Customization** | Vector API, shaders, bitmaps, and card stocks | [DECK_PIPELINE.md](../../DECK_PIPELINE.md) · [EATSCRIPT_CARD_CUSTOMIZATION.md](../../EATSCRIPT_CARD_CUSTOMIZATION.md) |
| **Themes & Backgrounds** | Procedural felt shaders, lighting, gobos | [THEME_PIPELINE.md](../../THEME_PIPELINE.md) · [EATSCRIPT_BACKGROUND_PIPELINE.md](../../EATSCRIPT_BACKGROUND_PIPELINE.md) |
| **Auto-Play, Replays & Tutorials** | Solvable deals, solver heuristics, screensaver & transport | [AUTOPLAY_REPLAY_AND_TUTORIAL_PIPELINE.md](../../AUTOPLAY_REPLAY_AND_TUTORIAL_PIPELINE.md) |
| **Audio & Foley Resynthesis** | Procedural card snaps, shuffles, and ambience | [FOLEY_RESYNTHESIS_PIPELINE.md](../../FOLEY_RESYNTHESIS_PIPELINE.md) |
| **Procedural Art & Solitaire** | Procedural baroque artwork & rule generation | [PROCEDURAL_PIPELINE.md](../../PROCEDURAL_PIPELINE.md) · [PROCGEN_SOLITAIRE.md](../../PROCGEN_SOLITAIRE.md) |
| **Stories Engine** | Narrative progression & multi-game series | [STORIES_ENGINE.md](../../STORIES_ENGINE.md) |

---

## Live URL Parameters

You can link directly into SolEngine from any documentation page or external site:

| URL Pattern | Behavior |
| :--- | :--- |
| `https://solitaireengine.org/?game=freecell` | Launch directly into a specific game ID |
| `https://solitaireengine.org/?gist=<GIST_ID>` | Load a custom `.eats` file or multi-file GitHub Gist |
| `https://solitaireengine.org/?renderer=webgl` | Force the WebGL2 fallback renderer |
