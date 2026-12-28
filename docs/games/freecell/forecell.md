---
id: "forecell"
name: "ForeCell"
aka: []
family: "FreeCell"
ancestor: "freecell"
decks: 1
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/freecell.eats"
video: null
---

# ForeCell

> **One-line summary:** Classic FreeCell predecessor with all 4 Free Cells initially occupied, 8 six-card columns building down in alternating colors, and Kings-only empty columns.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `forecell` |
| **Family** | [FreeCell](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open |
| **Status** | `implemented` *(documented; verified seed `2026`)* |
| **Eatscript Source** | [games/freecell.eats](../../../games/freecell.eats) |
| **Play Online** | [Play ForeCell](https://solitaireengine.org/?game=forecell) |

---

## 1. History & Lineage

*ForeCell* is an early predecessor to modern [FreeCell](./freecell.md) in which all four Free Cells begin occupied and empty tableau columns are restricted to Kings `[WolterSolitaire]`, `[PySolFC]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Deck(s):** 1 standard 52-card deck.
- **Free Cells (`0..3`):** 4 single-card cells, each initially dealt 1 face-up card.
- **Foundations (`4..7`):** 4 piles building up in suit A → K.
- **Tableau (`8..15`):** 8 columns × 6 face-up cards each (48 cards); build down in alternating colors with FreeCell supermoves; only Kings may fill empty columns.

---

## 3. Eatscript Implementation Mapping

Defined in [games/freecell.eats](../../../games/freecell.eats): `freecell_eval`, `freecell_pick`, `forecell_drop`, `fc4_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 2026`, replay-verified by `solcli`).

---

## 5. References

- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
