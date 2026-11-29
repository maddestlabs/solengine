# Procedural Solitaire Layouts (`PROCGEN_SOLITAIRE.md`)

> **Core Breakthrough:** SolEngine separates **solitaire mechanics** from **card geometry**, turning seeded procedural layouts into playable level design. In aesthetic games like **Memory Infinite**, procedural layouts deliver endless spatial variety; in occlusion-driven games like **Golf Infinite**, **Card Mahjong Infinite**, and **Black Hole Infinite**, every procedural shape generates a genuinely different dependency graph and tactical puzzle.

---

## 1. Why This Is Seminal for SolEngine

Traditional solitaire collections grow by duplicating rules into dozens of near-identical variants (*Clockwork Dial* vs. *Black Hole*, *Memory Figure-8* vs. *Clockwork Memory*). SolEngine already pioneers procedural cards, backgrounds, audio foley, and ambience — **procedural layouts** complete the picture:

1. **Zero Library Clutter:** Instead of shipping 15 slightly different TriPeaks, Black Hole, or Memory clones, SolEngine provides flagship **Infinite** games (*Memory Infinite*, *Golf Infinite*, *Card Mahjong Infinite*, *Black Hole Infinite*) that generate infinite, valid, seeded boards.
2. **Geometry as Gameplay:** Because `ScriptRuleEngine::isCardBlocked()` evaluates 2D Oriented Bounding Box (SAT) occlusion directly from card poses and `zIndex` layers, *any* procedural shape automatically produces accurate blocking, uncovering, and auto-flip rules — no hardcoded DAG tables required.
3. **Aspect-Ratio Invariance:** All procedural layouts are authored in **card-unit space** (1 card = `1.0 × 1.4` units) and uniformly auto-fitted into the viewport's safe area, ensuring the exact same overlap/blocking graph on desktop widescreen, ultrawide, and mobile portrait.
4. **Decoupled Deal & Layout Seeds (`deal:layout`):** Players who discover a procedural board they love can **Lock Current Layout** in the Seed Dialog (`#`). Locking pins `layoutSeed_` while **Random / New Deal** reshuffles the cards (`seed_`), and dual seeds (`9104:4821`) can be copied, pasted, and replayed from Seed History.

---

## 2. The 3-Layer Procedural Layout Architecture

Every procedural layout flows through three composable stages:

```text
[1. Generators]                [2. Symmetry Operators]       [3. Constraints & Auto-Fit]
  - Parametric Curves            - layout_mirror_x()           - layout_prune_overlaps(pad, even)
    (Clockwork, Figure-8,        - layout_mirror_y()           - layout_trim_to(maxN)
     Archway, Wave, Rose)        - layout_mirror_xy() (4x)     - Game-specific deck/pair parity
  - Proven-Part Motifs           - layout_rotate_n(N)            via on_configure(layout_seed)
    (Quadrant clusters)          (Preserves explicit zIndex!)  - layout_apply(...) uniform fit
  - ASCII Layout DSL
    layout_from_ascii("""...""")
```

### EatScript Procedural Layout API

| Function | Purpose |
| --- | --- |
| `on_configure(layout_seed)` | Pre-deal hook that configures `tableaus`, `tableau_deal_counts`, and deck filters before deck construction. |
| `config_tableaus(n, per_tab)` / `config_deal_counts(list)` | Sets dynamic zone count and cards-per-zone per seed. |
| `config_deck(decks, suits, exclude_ranks)` | Guarantees exact card counts (e.g., exact rank pairs for Memory and Card Mahjong). |
| `config_all_face_up(bool)` | Toggles initial face-up state dynamically. |
| `get_seed()` / `get_layout_seed()` | Returns deal seed and effective layout seed (locked or coupled). |
| `seed_hash(s, i)` / `seed_int(s, i, lo, hi)` / `seed_float(s, i)` | Pure stateless deterministic mixing (safe across window resizes; never mutates `rngState_`). |
| `layout_begin()` / `layout_add(ux, uy, deg, z)` | Builds slots in card-width units (`1.0 × 1.4`). |
| `layout_mirror_x()` / `layout_mirror_y()` / `layout_mirror_xy()` | Mirrors motifs across axes while preserving `zIndex` layers. |
| `layout_rotate_n(n)` | Replicates a motif radially $N$ times while preserving `zIndex` layers. |
| `layout_preset(name, seed)` | Seeded planar shape generator (`"random"`, `"clockwork"`, `"figure8"`, `"archway"`, `"wave"`, `"diamond"`, `"symmetry"`, `"grid"`). |
| `layout_gen_partition(seed, total, min_d, max_d)` | Generative integer partitioner: splits `total` cards into variable symmetric pile counts & depth profiles (uniform, deep-core, deep-rim, gravity wells, palindromic). |
| `layout_gen_cosmos(seed, counts, first_z, found_z, ...)` | Multiplicative fanned-cosmos generator (concentric orbits, 2–4 arm spirals, 3–6 petal polar roses, synthesized bilateral/quad motifs, curved columns) with iterative clearance relaxation & auto-fit. |
| `layout_gen_layered(seed, target, layers, mode)` | Constructive layered DAG builder: `"cascade"` (multi-layer overlapping profiles × continuous wave/arch/chevron warps) and `"pagoda"` (symmetric footprint growth + supported 3D layer extrusion). |
| `layout_from_ascii(diagram, col_step, row_step, z, ox, oy)` | Authoring helper for custom/user-made layouts (e.g., *Windmill*) — not used by procedural *Infinite* games. |
| `layout_prune_overlaps(pad, enforce_even)` | Removes OBB-colliding slots and optionally enforces even pair counts. |
| `layout_apply(first_zone, bw, bh, pad_top, pad_bot, pad_x)` | Computes exact rotated bounding box and uniformly scales/centers all zones. |
| `check_obb_overlap(...)` | Exposes native 2D SAT OBB overlap test directly to EatScript. |

### Companion UX Systems
- **Native Bitmask Clearing Solver:** [solitaire_solver.cpp](file:///c:/git/solengine/src/game/solitaire_solver.cpp) precomputes a 64-bit `blockingMask[64]` from `ScriptRuleEngine::isCardBlockedByPile`, enabling millisecond-speed solvable deal verification and full-length Game Browser previews across arbitrary procedural clearing layouts.
- **Smart Empty-Space Stat Cards:** [table_renderer.cpp](file:///c:/git/solengine/src/render/table_renderer.cpp) scores 9 open-space candidates around the active piles to place stat cards in empty felt pockets, with hover fade/pass-through and a unified collapse toggle (`−` header button, hotkey `I`, and Command Palette `"Cycle Stat Cards"`).

---

## 3. Proven Implementations

### Memory Infinite (`games/memory.eats`) — *Aesthetic & Spatial Procgen*
- Replaced standalone *Memory (Figure-8)* and *Clockwork Memory* variants.
- Calls `layout_preset("random", lseed)` across 7 families (*Clockwork*, *Figure-8*, *Archway*, *Twin Wave*, *Diamond Palace*, *Symmetry*, *Grid*) with asymmetric cutouts and guaranteed zero-overlap even pairs (`12–36` cards).
- Proved `on_configure(layout_seed)`, stateless seed hashing, card-unit auto-fit, and Lock Layout (`deal:layout`).

### Golf Infinite (`games/golf.eats`) — *Constructive Cascade DAG Procgen*
- Replaced standalone *Clockwork Dial* while keeping classic *Golf*, *TriPeaks*, and *Black Hole*.
- Uses `layout_gen_layered(lseed, 24..34, 3..5, "cascade")` to synthesize unique multi-layer cascading DAGs (variable row-width profiles, peaks/valleys/diamonds/twin-ridges × continuous wave/arch/chevron warps) alongside variable radial spokes (8–12 spokes × 2–3 deep).
- Zero hardcoded templates or ASCII maps; auto-flips its front layer on deal and solves natively via the 64-bit OBB blocking bitmask.

### Black Hole Infinite (`games/golf.eats`) — *Open-Information Pure-Skill Procgen*
- Zero Stock, all 51 tableau cards face-up from frame 1, pulling into the Ace of Spades (±1 rank, wrapping K ↔ A).
- Uses `layout_gen_partition(lseed, 51, 2, 4)` + `layout_gen_cosmos(...)` (~80% of seeds) to compose variable pile counts (`13–21` piles, depths `2–4` summing to 51) with concentric orbits, 2–4 arm spirals, 3–6 petal polar roses, synthesized bilateral/quad motifs (with clearance relaxation), or curved quasar columns — plus `layout_gen_layered(lseed, 51, 4..5, "cascade")` (~20% of seeds) for 51-card layered open-information cascades.
- Backed by the 64-pile native bitmask clearing solver (`kMaxPiles = 64`), enabling full solvability and Game Browser previews across both fanned and 51-zone layered open-information boards.

### Windmill (`games/windmill.eats`) — *ASCII Layout DSL Showcase*
- Classic 2-deck Windmill (*Propeller*) authored with two overlaid `layout_from_ascii(...)` diagrams (`\ / #` angled corner foundations + `| -` radiating windmill sails) — zero manual trig or pixel math.

### Card Mahjong Infinite (`games/mahjong.eats`) — *Constructive 3D Pagoda Procgen*
- Bridges **Memory** (equal-rank pair matching) and **Golf** (multi-layer blocking stacks).
- Uses `layout_gen_layered(lseed, 36..52, 3..4, "pagoda")` to synthesize a non-overlapping symmetric base footprint (Quad, Bilateral Wing, Radial Pagoda, or Procedural Shanghai Turtle) and constructively extrude supported 3D upper layers to an exact multiple of 4 (`36–52` cards) with zero floating cards and zero hardcoded templates or ASCII maps.
- Uses `can_target` / `on_target` + `is_card_blocked` + `deal_solvable_pairs` so every board is guaranteed solvable as players peel exposed matching pairs from the top layers down.

### Buried Memory Infinite (`games/memory.eats`) — *Occluded Excavation Memory Procgen*
- Combines **Memory** (face-down pair matching) with **Pyramid / Mahjong** 2D OBB occlusion across constructive 3–4 layer Cascades (`18–26` cards) and compact 3-tier 3D Pagodas (`24` cards: Quad, Wing, Radial, Mini-Turtle).
- Uses 2 suits (`8–13` exact unique pairs) + `deal_solvable_pairs` (preserving face-down state), guaranteeing every procedural board is **100% deadlock-free and winnable**.

---

## 4. Future Procedural Solitaire Roadmap

### A. Pyramid / Giza Infinite *(Sums to 13)*
- **Concept:** Apply the Golf Infinite layered procedural pipeline to Pyramid solitaire (pair unblocked cards summing to 13; Kings clear solo) with Stock/Waste or open *Giza* mode.
- **Mechanical Payoff:** Twin Pyramids, Ziggurats, Hourglasses, Archways, and ASCII Temples dramatically alter which complementary ranks are trapped beneath each other.
- **Engine Fit:** Can share the exact same 64-bit `blockingMask` native solver extension for fast solvable deals.

### B. Adjacency / Monte Carlo Infinite *(Spatial Neighbor Pairing)*
- **Concept:** Pair equal-rank cards that are **physically adjacent** on the felt (within `~1.6 × cw` center distance), rather than hardcoded 5×5 grid indices.
- **Mechanical Payoff:** The layout literally defines the adjacency graph — *Rings* wrap around, *Figure-8s* form high-traffic central hubs, *Diamonds* create tight diagonal clusters, and *Waves* create narrow chokepoints.

### C. Procedural Dungeon & Campaign Solitaire *(Fairytale / RPG Solitaire)*
- **Concept:** Combine procedural layered layouts with SolEngine's card tags (`add_card_tag`, `card_has_tag`, `set_card_stat`) to turn each board into a **themed dungeon chamber**:
  - **Shape = Room Archetype:** *Archway* = Castle Gate, *Diamond Fortress* = Vault, *Cascading Wave* = River Crossing, *ASCII Map* = Boss Chamber.
  - **Mechanical Twists:** Clearing one wing uncovers a **Key** card that unlocks a **Sealed/Locked** card on the opposite wing; **Wild/Torch** cards clear any rank; **Hazard/Curse** cards require adjacent clearing; **Treasure** cards grant bonus streaks or relics across a multi-room run.
  - **Progression:** Chain 3–5 seeded procedural rooms into a roguelike solitaire run where the player's remaining Stock or score carries forward.
