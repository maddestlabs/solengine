---
id: "kingcell"
name: "KingCell"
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

# KingCell

> **One-line summary:** FreeCell variant where tableau columns build down regardless of suit, balanced by restricting empty columns to Kings only.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `kingcell` |
| **Family** | [FreeCell](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open |
| **Status** | `implemented` *(documented; verified seed `2026`)* |
| **Eatscript Source** | [games/freecell.eats](../../../games/freecell.eats) |
| **Play Online** | [Play KingCell](https://solitaireengine.org/?game=kingcell) |

---

## 1. History & Lineage

*KingCell* relaxes [FreeCell](./freecell.md)'s alternating-color tableau rule to any-suit descending sequences while restricting empty columns to Kings `[WolterSolitaire]`, `[PySolFC]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Deck(s):** 1 standard 52-card deck.
- **Free Cells (`0..3`):** 4 empty single-card cells.
- **Foundations (`4..7`):** 4 piles building up in suit A → K.
- **Tableau (`8..15`):** 8 face-up columns (`[7, 7, 7, 7, 6, 6, 6, 6]`); build down regardless of suit with FreeCell supermoves; only Kings may fill empty columns.

---

## 3. Eatscript Implementation Mapping

Defined in [games/freecell.eats](../../../games/freecell.eats): `kingcell_eval`, `kingcell_pick`, `kingcell_drop`, `fc4_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 2026`, replay-verified by `solcli`).

---

## 5. References

- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
