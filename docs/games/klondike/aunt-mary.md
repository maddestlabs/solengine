---
id: "aunt_mary"
name: "Aunt Mary"
aka: []
family: "Klondike"
ancestor: "klondike_draw_1"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/klondike.eats"
video: null
---

# Aunt Mary

> **One-line summary:** Tight 6-column open-tableau Klondike — 1 to 6 face-up cards, alternating-color runs, Kings on empty columns, Draw 1 with 0 redeals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `aunt_mary` |
| **Family** | [Klondike](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/klondike.eats](../../../games/klondike.eats) |
| **Play Online** | [Play Aunt Mary](https://solitaireengine.org/?game=aunt_mary) |

---

## 1. History & Lineage

*Aunt Mary* trims *Klondike*'s tableau down to six open columns (21 cards dealt face-up) and restricts the 31-card stock to a single pass `[SolSuite]`, `[PySolFC]`, `[WolterSolitaire]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 1 standard 52-card deck (52 cards).
- **Stock (`0`):** 31 cards face-down.
- **Waste (`1`):** Empty.
- **Foundations (`2..5`):** 4 empty piles (suit-up A → K).
- **Tableau (`6..11`):** 6 columns dealt `[1, 2, 3, 4, 5, 6]` (21 cards, **all face-up**).

### Play Mechanics
- **Tableau Build:** Down in **alternating colors**; **ordered runs** move together; **Kings only** fill empty columns.
- **Stock / Redeals:** Draw 1 to Waste; **0 redeals**.

---

## 3. Eatscript Implementation Mapping

Defined in [games/klondike.eats](../../../games/klondike.eats): `ba_eval`, `ba_can_pick`, `am_can_drop`, `wh_stock`, `klondike_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 30` replay-verified via `solcli`).

---

## 5. References

- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
