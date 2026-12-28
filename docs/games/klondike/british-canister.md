---
id: "british_canister"
name: "British Canister"
aka: []
family: "Klondike"
ancestor: "canister"
decks: 1
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/klondike.eats"
video: null
---

# British Canister

> **One-line summary:** Classic 1890s open 8-column Canister — build down in alternating colors strictly one card at a time, with only Kings permitted in empty columns.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `british_canister` |
| **Family** | [Klondike](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open |
| **Status** | `implemented` *(documented; low-win-rate solver blocker logged)* |
| **Eatscript Source** | [games/klondike.eats](../../../games/klondike.eats) |
| **Play Online** | [Play British Canister](https://solitaireengine.org/?game=british_canister) |

---

## 1. History & Lineage

*British Canister* is the strict 1890s Victorian ruleset for [Canister](./canister.md): alternating colors, single-card moves only, and Kings-only empty columns `[WolterSolitaire]`, `[PySolFC]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Deck(s):** 1 standard 52-card deck.
- **Foundations (`2..5`):** 4 piles building up in suit A → K.
- **Tableau (`6..13`):** 8 open columns (`[7, 7, 7, 7, 6, 6, 6, 6]`); build down in alternating colors (single cards only); only Kings fill empty spaces.

---

## 3. Eatscript Implementation Mapping

Defined in [games/klondike.eats](../../../games/klondike.eats): `can8_eval`, `brcan_pick`, `brcan_drop`, `klondike_status`.

---

## 4. Solver Considerations

- **Seed Status:** `placeholder` — native generic solver scanned 15,000 seeds (12.9s) with 0 wins (1890s Victorian rules: single-card alt-color, Kings-only empty, 0 cells, 0 stock has <0.007% natural win rate; logged in `catalog.json` `seed_notes`).

---

## 5. References

- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
