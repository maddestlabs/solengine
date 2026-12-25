---
title: Engine & Eatscript Overview
---

# Engine & Eatscript Reference

SolEngine is a **C++20 / WebGPU / WebGL2** procedural solitaire sandbox driven by **Eatscript** — a Pythonic scripting dialect with direct access to game rules, layouts, tabletop shaders, card artwork, synthesized foley, and ambience.

> **Looking for every function on one page?** Open the **[One-Page API Cheatsheet](/engine/cheatsheet)** — color-coded by subsystem, live-filterable, and click-to-copy.

## Subsystem Guides

| Guide | Covers |
| :--- | :--- |
| **[Packages, Presets & Gists](/engine/packages)** | All 12 `sol.define_*` constructors, `sol.define_preset`, and `?gist=` sharing |
| **[Games, Rules & Layouts](/engine/games)** | `sol.define_game`, `sol.define_series`, board queries/mutations, procedural layouts, HUD widgets & Help docs |
| **[Decks & Card Backs](/engine/decks)** | `sol.define_deck`, `sol.define_card_back`, `CardCanvas` (`ctx.*`), Baroque relief & metallic finishes |
| **[Themes, ProcTex & PostFX](/engine/themes)** | `sol.define_theme`, 34 `tex.*` procedural texture nodes, and `sol.define_postfx` WGSL/GLSL passes |
| **[Audio, Ambience & Music](/engine/audio)** | `sol.define_sound_pack` (`audio.*`), `sol.define_ambience`, `sol.define_music`, and `sol.define_playlist` |
| **[Victory Animations](/engine/victory)** | `sol.define_victory_anim`, multi-stage choreography, classic trails, and scripted `vic.*` 3D celebrations |
| **[Eatscript Language & Stdlib](/engine/eatscript)** | Syntax, `math.*`, `string.*`, `eat.param`, determinism & solver safety |

👉 Also see the **[Eatscript v2 Unified Format Specification](../eats-v2-revamp.md)**.

---

## Modular Library Architecture

SolEngine is cleanly layered into decoupled C++20 static libraries so headless tools, terminal frontends, and GPU clients share the exact same Eatscript rule & audio runtime:

| Target | Responsibility | Dependencies |
| :--- | :--- | :--- |
| **`eats_script`** | Eatscript lexer, parser, VM, evaluator, stdlib & WGSL transpiler | C++20 stdlib only |
| **`solengine_game`** | Headless `SolitaireBoard`, `ScriptRuleEngine`, `SolitaireSolver`, `GameRegistry`, `EatsPackageLoader`, `CommandRegistry`, `MoveCommandParser`, sessions & replays | `eats_script` (zero GPU / audio / windowing) |
| **`solengine_audio`** | Pure-CPU `AudioFoleyEngine` (procedural foley, `.eats` sound packs, environmental ambience, `libxmp-lite` tracker music) | `solengine_game`, `miniaudio`, `libxmp-lite` |
| **`solengine_core` / `solengine_render`** | 2D batch renderer, WebGPU/WebGL2 table renderer, lighting, ProcTex, PostFX, and dialogs | `solengine_audio`, GLFW / WebGPU |
| **`solcli` / `soltui`** | Pure-CPU solver/audit CLI (`solcli`) and SSH-safe cross-platform Terminal Edition (`soltui`, powered by single-header `include/eatsbits/tui/eats_tui.hpp`) | `solengine_game` only (zero GPU / audio) |

---

## Core Engine Pipeline Specs

These deep-dive architecture specs live under `docs/pipelines/` and `docs/design/` and are being progressively integrated into this reference section:

| Pipeline | Scope | Document |
| :--- | :--- | :--- |
| **Game API & Interactive Help** | `sol.define_game`, zone callbacks, live help & odds sidebar | [GAME_API_AND_HELP_PIPELINE.md](../pipelines/GAME_API_AND_HELP_PIPELINE.md) |
| **Deck & Card Customization** | Vector API, shaders, bitmaps, and card stocks | [DECK_PIPELINE.md](../pipelines/DECK_PIPELINE.md) · [EATSCRIPT_CARD_CUSTOMIZATION.md](../pipelines/EATSCRIPT_CARD_CUSTOMIZATION.md) |
| **Themes & Backgrounds** | Procedural felt shaders, lighting, gobos | [THEME_PIPELINE.md](../pipelines/THEME_PIPELINE.md) · [EATSCRIPT_BACKGROUND_PIPELINE.md](../pipelines/EATSCRIPT_BACKGROUND_PIPELINE.md) |
| **Auto-Play, Replays & Tutorials** | Solvable deals, solver heuristics, screensaver & transport | [AUTOPLAY_REPLAY_AND_TUTORIAL_PIPELINE.md](../pipelines/AUTOPLAY_REPLAY_AND_TUTORIAL_PIPELINE.md) |
| **Audio & Foley Resynthesis** | Procedural card snaps, shuffles, and ambience | [FOLEY_RESYNTHESIS_PIPELINE.md](../pipelines/FOLEY_RESYNTHESIS_PIPELINE.md) |
| **Statistics & Analytics** | Per-game history, IndexedDB persistence, GPU charts & seed replay | [STATISTICS_PIPELINE.md](../pipelines/STATISTICS_PIPELINE.md) |
| **Open Card Layout Format** | Portable `card-layout/1` JSON blueprints & tabletop snapshots | [CARD_LAYOUT_SPEC.md](../design/CARD_LAYOUT_SPEC.md) |
| **Procedural Art & Solitaire** | Procedural baroque artwork & rule generation | [PROCEDURAL_PIPELINE.md](../pipelines/PROCEDURAL_PIPELINE.md) · [PROCGEN_SOLITAIRE.md](../design/PROCGEN_SOLITAIRE.md) |
| **Stories Engine** | Narrative progression & multi-game series | [STORIES_ENGINE.md](../design/STORIES_ENGINE.md) |

---

## Live URL Parameters

You can link directly into SolEngine from any documentation page or external site:

| URL Pattern | Behavior |
| :--- | :--- |
| `https://solitaireengine.org/?game=freecell` | Launch directly into a specific game ID |
| `https://solitaireengine.org/?gist=<GIST_ID>` | Load a custom `.eats` file or multi-file GitHub Gist |
| `https://solitaireengine.org/?renderer=webgl` | Force the WebGL2 fallback renderer |
