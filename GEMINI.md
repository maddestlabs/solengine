# SolEngine Guidelines & AI Agent Rules

## CRITICAL POLICY: NO AUTOMATED TESTS OR BACKGROUND GPU/AUDIO PROCESSES

### 1. Absolute Prohibition of Automated Testing
- **Under NO circumstances should automated tests be run.**
- The user actively tests updates manually. Test execution is strictly reserved for the user unless explicitly and manually requested (e.g., "run tests now").
- Strictly prohibited from running automatically:
  - Unit test binaries (`solengine_tests.exe`, `*test*.exe`, `*diag*.exe`).
  - Test suites and test runners (`ctest`, `ninja test`).
  - Build script test flags (`.\build.ps1 -Test`).
  - Smoke tests or headless verification flags (`--smoke-test`, `--headless`).
  - Ad-hoc diagnostic or verification binaries.
- Do NOT run tests under the guise of "debugging", "diagnostics", or "verifying changes".

### 2. Windows System Stability and Background Process Safety
- Executables in this repository initialize hardware graphics contexts (WebGPU / `wgpu-native`, DirectX, Vulkan, OpenGL) or real-time audio threads. Running them in subshells or pushing them to background tasks hangs the process, leaks GPU/audio contexts, and stalls Windows and Antigravity IDE.
- If the user explicitly requests compiling or building, ALWAYS specify flags that inhibit running or launching:
  - When running `build.ps1`: pass `-NoRun -NoLaunch`.
  - When running `cmake --build`: only target specified non-test targets, and never execute the resulting binary.

---

## Documentation & Pipeline Reference Index

All engine pipeline specifications, architecture blueprints, and design plans live under `docs/` (keeping the repository root clean):

### Pipelines (`docs/pipelines/`)
- `docs/pipelines/GAME_API_AND_HELP_PIPELINE.md` — `sol.define_game`, zone callbacks, live help & odds sidebar
- `docs/pipelines/DECK_PIPELINE.md` — Card deck lifecycle, `.eatp` packaging, and card stocks
- `docs/pipelines/EATSCRIPT_CARD_CUSTOMIZATION.md` — Procedural card rendering & retained vector display lists
- `docs/pipelines/THEME_PIPELINE.md` — Themes, lighting, gobos, and tabletop visual pipeline
- `docs/pipelines/EATSCRIPT_BACKGROUND_PIPELINE.md` — Procedural table & environment shaders and offscreen baking
- `docs/pipelines/AUTOPLAY_REPLAY_AND_TUTORIAL_PIPELINE.md` — Solvable deals, solver heuristics, replays & tutorials
- `docs/pipelines/FOLEY_RESYNTHESIS_PIPELINE.md` — Procedural card snaps, shuffles, and audio foley synthesis
- `docs/pipelines/PROCEDURAL_PIPELINE.md` — General procedural art pipeline & architecture guide
- `docs/pipelines/PROCEDURAL_BAROQUE_ART_PIPELINE.md` — Baroque ornamental primitives and 3D bas-relief shading math

### Architecture, Design & Roadmaps (`docs/design/`)
- `docs/design/BLUEPRINT.md` — Core Eatsbits / SolEngine architectural blueprint
- `docs/design/STORIES_ENGINE.md` — Narrative progression & multi-game series engine
- `docs/design/NATIVE_EXPORT.md` — Native export architecture
- `docs/design/PROCGEN_SOLITAIRE.md` — Procedural solitaire layout & rule generation
- `docs/design/VIDEOGAME_SOLITAIRE.md` — Video-game solitaire design notes
- `docs/design/WEBGL2_PLAN.md` — WebGL2 fallback renderer plan
- `docs/design/Performance-audit.md` — Performance audit findings
- `docs/design/todo.md` — Procedural Baroque deck implementation tasks
- `docs/design/todo-local.md` — Local working to-do list

### Public Docs Site (`docs/`)
- VitePress site covering `docs/guide/`, `docs/engine/`, and `docs/games/` (`docs/pipelines/` and `docs/design/` are excluded from VitePress compilation via `srcExclude` in `docs/.vitepress/config.mts`).

