---
id: "memory_infinite"
name: "Memory Infinite"
aka: ["Memory Engine", "Procedural Memory", "Memory Procgen", "Shaped Memory"]
family: "Memory"
ancestor: "memory"
decks: 1
info_type: "hidden"
mechanic: "matching"
status: "documented"
eatscript: "../../../games/memory.eats"
video: null
---

# Memory Infinite

> **One-line summary:** Seeded procedural Memory — generates radial, symmetric, and shaped layouts on every seed, always guaranteed exact rank pairs, with optional layout locking.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `memory_infinite` |
| **Family** | [Memory Family](./README.md) |
| **Decks** | 24-card subset (12 exact pairs, 2 suits; varies by seed) |
| **Information Model** | Hidden (`visibility: "closed"`) |
| **Status** | `documented` · `implemented` |
| **Eatscript Source** | [games/memory.eats](../../../games/memory.eats#L464) |
| **Play Online** | [Play Memory Infinite](https://solitaireengine.org/?game=memory_infinite) |

---

## 1. History & Lineage

- **Origin:** An original SolEngine procedural variant (2026) expanding [Memory (Concentration)](./memory.md) into shaped, non-occluded generative boards. Supersedes the earlier standalone `memory_figure8` and `clockwork_memory` entries in [catalog.json](../catalog.json).

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** Exact equal-rank pairs drawn from 2 suits (`suit_count: 2`, default `tableaus: 24`), dealt face-down with no occlusion.
- **Layout Families (7):** `CLOCKWORK`, `FIGURE-8`, `ARCHWAY`, `TWIN WAVE`, `DIAMOND PALACE`, `SYMMETRY`, and `GRID`.

### Play Mechanics
- Flip any two face-down cards. Matching ranks move to the Matched Pairs pile (`zone 0`); mismatched cards flip back face-down.
- Lock any generated layout in the Seed Dialog to reshuffle cards onto your favorite shape.
- Undo is disabled (`allow_undo: False`).

### Win & Loss Conditions
- **Victory:** Match and collect all pairs in as few turns as possible.
- **Loss:** None — every deal consists strictly of exact pairs.

---

## 3. Eatscript Implementation Mapping

Defined in [games/memory.eats](../../../games/memory.eats#L464) (`layout: "grid"`, `grid_cols: 8`, `stock_deal_mode: "none"`).

- **Zones:** `0` = Matched Pairs discard, `1..N` = face-down card slots.
- **Callbacks:** `mem_engine_configure`, `mem_engine_on_deal`, `mem_engine_layout`, `mem_engine_card_action`, `mem_engine_layout_family`, `memory_can_pick`, `memory_can_drop`, `mem_engine_on_card_click`, `mem_engine_on_demo_step`, `mem_engine_status`.
- **Stats:** `TURNS` (pair-flip attempts), `PAIRS` (pairs found).

---

## 4. Solver Considerations

- **Seed Status:** `not_applicable` (`supports_solver: False`). Pure hidden-information memory game with no lose condition.
