---
id: "buried_memory_infinite"
name: "Buried Memory Infinite"
aka: ["Pyramid Memory Infinite", "Stacked Memory Infinite", "Layered Memory Infinite"]
family: "Memory"
ancestor: "buried_memory"
decks: 1
info_type: "hidden"
mechanic: "matching"
status: "documented"
eatscript: "../../../games/memory.eats"
video: null
---

# Buried Memory Infinite

> **One-line summary:** Seeded generative occluded Memory — synthesizes unique multi-layer cascades and 3-tier 3D pagodas on every seed, reverse-dealt across unique pairs so every board is 100% deadlock-free.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `buried_memory_infinite` |
| **Family** | [Memory Family](./README.md) |
| **Decks** | 16–26 card subset (8–13 unique pairs, 2 suits) |
| **Information Model** | Hidden (`visibility: "closed"`) |
| **Status** | `documented` · `implemented` |
| **Eatscript Source** | [games/memory.eats](../../../games/memory.eats#L960) |
| **Play Online** | [Play Buried Memory Infinite](https://solitaireengine.org/?game=buried_memory_infinite) |

---

## 1. History & Lineage

- **Origin:** An original SolEngine procedural variant (2026) extending [Buried Memory](./buried-memory.md) with 9 generative cascade and pagoda layout families.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 16 to 26 face-down cards (8 to 13 exact unique rank pairs, Spades + Hearts; default `tableaus: 24` for pagodas).
- **Layout Families (9):** `PEAKS`, `VALLEY`, `DIAMOND`, `TWIN RIDGE`, `TERRACE`, `QUAD PAGODA`, `WING PAGODA`, `RADIAL PAGODA`, and `TURTLE PAGODA`.

### Play Mechanics
- Flip two unblocked face-down cards per turn. Equal-rank pairs are cleared to the Matched Pairs pile (`zone 0`), exposing cards beneath them. Mismatched cards flip back face-down.
- Undo is disabled (`allow_undo: False`).

### Win & Loss Conditions
- **Victory:** Excavate and match all exact pairs in as few turns as possible.
- **Loss:** None — every board is reverse-dealt via `deal_solvable_pairs(1, N)` to guarantee zero deadlocks.

---

## 3. Eatscript Implementation Mapping

Defined in [games/memory.eats](../../../games/memory.eats#L960) (`layout: "grid"`, `grid_cols: 6`, `stock_deal_mode: "none"`).

- **Zones:** `0` = Matched Pairs discard, `1..N` = generated layered face-down card slots.
- **Callbacks:** `bmi_configure`, `bmi_on_deal`, `bmi_layout`, `bmi_card_action`, `bmi_layout_family`, `memory_can_pick`, `memory_can_drop`, `bmi_on_card_click`, `bmi_turn_end`, `bmi_on_demo_step`, `bmi_status`.
- **Stats:** `TURNS` (pair-flip attempts), `PAIRS` (pairs excavated).

---

## 4. Solver Considerations

- **Seed Status:** `not_applicable` (`supports_solver: False`). Constructively reverse-dealt memory game.
