---
title: Eatscript Language & Standard Library
---

# Eatscript Language & Standard Library

**Eatscript** (`.eats`) is SolEngine's embedded Pythonic scripting language — designed to be instantly readable, deterministic for solver simulation, and safe to share across browsers via GitHub Gists.

👉 Full single-page reference: [Stdlib Cheatsheet](/engine/cheatsheet#stdlib)

---

## Syntax Highlights

- **Indentation-scoped blocks** (`def`, `if` / `elif` / `else`, `for`, `while`), `#` line comments, and triple-quoted `"""..."""` multi-line strings (ideal for embedded WGSL/GLSL shaders and ASCII layouts).
- **First-class functions & dictionaries:** Pass rule callbacks (`can_pick: my_pick`) and shader functions directly inside `sol.define_*({...})` dictionaries — avoiding global scope collisions when bundling multiple games or assets in one file.
- **Keyword arguments (`kwargs`):** Supported across `tex.*`, `ctx.*`, and engine helpers (e.g., `tex.fbm(scale_x=12.0, octaves=6)`).
- **Booleans & null:** Accepts both Python-style (`True`, `False`, `None`) and lowercase (`true`, `false`, `nil`).

---

## Standard Library Modules

| Namespace | Highlights |
| :--- | :--- |
| **Core** | `print`, `println`, `console.log|info|warn|error`, `str`, `int`, `len`, `abs`, `min`, `max`, `clamp`, `mix`, `lerp` |
| **`math.*`** | `sin`, `cos`, `tan`, `asin`, `acos`, `atan`, `atan2`, `tanh`, `floor`, `ceil`, `round`, `sqrt`, `pow`, `exp`, `log`, `log10`, `random` |
| **`string.*`** | `len`, `upper`, `lower`, `trim`, `starts_with`, `ends_with`, `contains`, `find`, `substr`, `replace`, `split`, `join` |
| **`eat.param`** | Declare tweakable host parameters (`eat.param(name, default, min, max)`) |
| **`sys.*` / `fs.*` / `host.*`** | Clock, env, sandboxed local file I/O, and host ABI introspection (CLI & desktop tooling) |

---

## Determinism & Solver Safety

Inside game rule callbacks (`can_pick`, `can_drop`, `on_drop`, `on_turn_end`, `eval_heuristic`), SolEngine runs your script both interactively and inside the lookahead solver. Always use deterministic helpers (`rand_int`, `seed_hash`, `seed_float`, `seed_int`) and check `is_solver_sim()` before triggering non-gameplay side effects like `show_toast` or `play_sound`.
