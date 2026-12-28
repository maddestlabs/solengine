---
id: "double_freecell"
name: "Double FreeCell"
aka: []
family: "FreeCell"
ancestor: "freecell"
decks: 2
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/freecell.eats"
video: null
---

# Double FreeCell

> **One-line summary:** Two-deck FreeCell by Thomas Warfield with 6 Free Cells, 10 ten-card columns, and 4 double-length wrapping Foundations (A–K–A–K in suit, pre-seeded with 4 Aces).

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `double_freecell` |
| **Family** | [FreeCell](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Open |
| **Status** | `implemented` *(documented; verified seed `41`)* |
| **Eatscript Source** | [games/freecell.eats](../../../games/freecell.eats) |
| **Play Online** | [Play Double FreeCell](https://solitaireengine.org/?game=double_freecell) |

---

## 1. History & Lineage

Invented by Thomas Warfield, *Double FreeCell* expands [FreeCell](./freecell.md) to two decks while keeping just four foundations that wrap from King back to Ace for 26-card suit towers `[WolterSolitaire]`, `[PySolFC]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Free Cells (`0..5`):** 6 empty single-card cells.
- **Foundations (`6..9`):** 4 piles pre-seeded with one Ace of each suit; build up in suit A → K and wrap A → K again (26 cards each).
- **Tableau (`10..19`):** 10 columns × 10 face-up cards (100 cards); build down in alternating colors with FreeCell supermoves; any card fills empty columns.

---

## 3. Eatscript Implementation Mapping

Defined in [games/freecell.eats](../../../games/freecell.eats): `dblfc_deal`, `dblfc_eval`, `dblfc_pick`, `dblfc_drop`, `dblfc_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 41`, replay-verified by `solcli`).

---

## 5. References

- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
