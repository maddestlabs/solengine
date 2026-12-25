---
id: "buried_memory"
name: "Buried Memory"
aka: ["Pyramid Memory", "Stacked Memory", "Layered Memory"]
family: "Memory"
ancestor: "memory"
decks: 1
info_type: "hidden"
mechanic: "matching"
status: "documented"
eatscript: "../../../games/memory.eats"
video: null
---

# Buried Memory

> **One-line summary:** Occluded 3-tier symmetrical Memory — flip and match 13 unique face-down rank pairs (26 cards) to excavate the buried layers beneath, reverse-dealt to be 100% deadlock-free.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `buried_memory` |
| **Family** | [Memory Family](./README.md) |
| **Decks** | 26-card subset (2 suits: Spades & Hearts) |
| **Information Model** | Hidden (`visibility: "closed"`) |
| **Status** | `documented` · `implemented` |
| **Eatscript Source** | [games/memory.eats](../../../games/memory.eats#L682) |
| **Play Online** | [Play Buried Memory](https://solitaireengine.org/?game=buried_memory) |

---

## 1. History & Lineage

- **Origin:** An original SolEngine variant (2026) combining classic [Memory (Concentration)](./memory.md) with multi-layer Mahjong-style occlusion.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 26 face-down cards — 13 exact unique rank pairs (`suit_count: 2`, Spades and Hearts).
- **3-Tier Quad-Symmetric Stack:**
  - **Layer 0** (`z = 0`, 14 cards): Wide base (`4 + 6 + 4`); outer wing tips open on Turn 1.
  - **Layer 1** (`z = 10`, 8 cards): Middle tier (`4 + 4`); outer 4 corners open on Turn 1.
  - **Layer 2** (`z = 20`, 4 cards): Central diamond crown; all 4 cards open on Turn 1.

### Play Mechanics
- Click two unblocked face-down cards to flip them. If their ranks match, the pair is cleared to the discard pile (`zone 0`), gradually uncovering the buried layers underneath. If they do not match, both flip back face-down.
- Undo is disabled (`allow_undo: False`).

### Win & Loss Conditions
- **Victory:** Excavate and match all 13 pairs in as few turns as possible.
- **Loss:** None — every deal is **reverse-dealt** across 13 unique pairs so deadlocks are impossible.

---

## 3. Eatscript Implementation Mapping

Defined in [games/memory.eats](../../../games/memory.eats#L682) (`layout: "grid"`, `grid_cols: 6`, `tableaus: 26`, `foundations: 1`, `stock_deal_mode: "none"`).

- **Zones:** `0` = Matched Pairs discard, `1..26` = stacked face-down cards.
- **Callbacks:** `bm_on_deal`, `bm_layout`, `memory_can_pick`, `memory_can_drop`, `bm_on_card_click`, `bm_turn_end`, `bm_on_demo_step`, `bm_status`.
- **Stats:** `TURNS` (pair-flip attempts), `PAIRS` (pairs found out of 13).

---

## 4. Solver Considerations

- **Seed Status:** `not_applicable` (`supports_solver: False`). Imperfect-information memory game; deadlock-free solvability is guaranteed mathematically by reverse-dealing.
