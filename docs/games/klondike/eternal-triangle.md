---
id: "eternal_triangle"
name: "Eternal Triangle"
aka: ["Lobachevsky"]
family: "Klondike"
ancestor: "klondike_draw_1"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/klondike.eats"
video: null
---

# Eternal Triangle

> **One-line summary:** Two-deck open triangle patience (also known as Lobachevsky) — 10 open columns dealt 1 to 10 (55 cards) building down alternating colors, Kings only to empty, with 10-card Stock deals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `eternal_triangle` |
| **Family** | [Klondike](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; verified seed `29`)* |
| **Eatscript Source** | [games/klondike.eats](../../../games/klondike.eats) |
| **Play Online** | [Play Eternal Triangle](https://solitaireengine.org/?game=eternal_triangle) |

---

## 1. History & Lineage

*Eternal Triangle* (also known as *Lobachevsky*) pairs a 10-column open ascending triangle with row-dealt Stock cards and Kings-only spaces `[WolterSolitaire]`, `[PySolFC]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 standard 52-card decks (104 cards).
- <ZoneRef zones="2-9">Foundations (Z2–Z9)</ZoneRef>: 8 piles building up in suit `A → K`.
- <ZoneRef zones="10-19">10-Column Open Triangle (Z10–Z19)</ZoneRef>: 10 open columns dealt `[1, 2, 3, 4, 5, 6, 7, 8, 9, 10]` (55 cards); build down in alternating colors; ordered runs move together; only Kings fill empty columns.
- <ZoneRef z="0">Stock (Z0)</ZoneRef>: 49 cards; click to deal 1 face-up card onto each of the 10 columns.

---

## 3. Eatscript Implementation Mapping

Defined in [games/klondike.eats](../../../games/klondike.eats): `etr_eval`, `etr_pick`, `etr_drop`, `etr_stock`, `etr_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 29`, replay-verified by `solcli`).

---

## 5. References

- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
