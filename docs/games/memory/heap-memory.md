---
id: "heap_memory"
name: "Heap Memory"
aka: ["Scatter Memory", "Messy Memory", "Scattered Concentration"]
family: "Memory"
ancestor: "memory"
decks: 1
info_type: "hidden"
mechanic: "matching"
status: "documented"
eatscript: "../../../games/memory.eats"
video: null
---

# Heap Memory

> **One-line summary:** Full 52-card face-down Memory dealt from a dropped deck scatter — flip unblocked pairs of matching rank and color (26 unique pairs) to peel away the messy heap layer by layer.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `heap_memory` |
| **Family** | [Memory Family](./README.md) |
| **Decks** | 1 (52 cards, 26 rank pairs) |
| **Information Model** | Hidden (`visibility: "closed"`) |
| **Status** | `documented` · `implemented` |
| **Eatscript Source** | [games/memory.eats](../../../games/memory.eats#L1215) |
| **Play Online** | [Play Heap Memory](https://solitaireengine.org/?game=heap_memory) |

---

## 1. History & Lineage

- **Origin:** An original SolEngine variant (2026) combining classic 52-card [Memory (Concentration)](./memory.md) with the `DeckDrop` scattered-heap deal from [52 Pickup](../52-card-pickup/fifty-two-card-pickup.md) and top-down spatial occlusion from [Buried Memory](./buried-memory.md).

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck (4 suits, 26 unique rank-and-color pairs: Red with Red, Black with Black), all dealt **face-down** from a mid-air `DeckDrop` scatter across the felt (`layout: "scatter"`).
- **Stock:** None (`stock_deal_mode: "none"`).
- **Reverse-Dealt Solvability:** Cards are assigned via `deal_solvable_pairs(1, 52, True)` across 26 unique `(rank, color)` pairs so every scattered spill is 100% deadlock-free regardless of pair-clearing order.

### Play Mechanics
- Click any two **unblocked** face-down cards (cards with no higher-layer card overlapping them) to flip them face-up.
- If their **rank and color** match (e.g. Q♥ + Q♦, 7♠ + 7♣), the pair is collected into the **Matched Pairs** stack (`zone 0`), uncovering any buried cards underneath.
- If they do not match, both cards flip back face-down after a brief pause.
- Undo is disabled (`allow_undo: False`).

### Win & Loss Conditions
- **Victory:** Clear and collect all 26 unique pairs (52 cards) into the Matched Pairs stack.
- **Loss:** None — because all 26 `(rank, color)` pairs are unique and reverse-dealt, deadlocks are mathematically impossible.

---

## 3. Eatscript Implementation Mapping

Defined in [games/memory.eats](../../../games/memory.eats#L1215) (`layout: "scatter"`, `tableaus: 52`, `foundations: 1`, `stock_deal_mode: "none"`).

- **Zones:** `0` = Matched Pairs stack (top-left), `1..52` = scattered single-card face-down slots with random 360° rotations and ascending `zIndex`.
- **Callbacks:** `hm_on_deal`, `hm_layout`, `memory_can_pick`, `memory_can_drop`, `hm_on_card_click`, `hm_turn_end`, `hm_on_demo_step`, `hm_status`.
- **Stats:** `PAIRS` (pairs excavated out of 26), `OPEN` (currently unblocked cards), `TURNS` (total pair-flip attempts).

---

## 4. Solver Considerations

- **Seed Status:** `not_applicable` (`supports_solver: False`). Imperfect-information memory game; initial solvability is ensured by reverse-dealing (`deal_solvable_pairs`).
