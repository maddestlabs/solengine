---
id: "haystack"
name: "Haystack"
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

# Haystack

> **One-line summary:** Open U-shaped patience with a central 8-card Haystack Reserve accepting any single card regardless of rank or suit, surrounded by 9 alternating-color columns.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `haystack` |
| **Family** | [FreeCell](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open |
| **Status** | `implemented` *(documented; verified seed `70`)* |
| **Eatscript Source** | [games/freecell.eats](../../../games/freecell.eats) |
| **Play Online** | [Play Haystack](https://solitaireengine.org/?game=haystack) |

---

## 1. History & Lineage

*Haystack* replaces multi-cell temporary storage with a single unlimited-stack central "Haystack" reserve nestled inside a U-shaped 9-column tableau `[WolterSolitaire]`, `[PySolFC]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Deck(s):** 1 standard 52-card deck.
- **Foundations (`2..5`):** 4 piles building up in suit A → K.
- **U-Shaped Tableau (`6..14`):** 9 open columns (`[5, 5, 5, 5, 4, 5, 5, 5, 5]` = 44 cards); build down in alternating colors (single cards); any card fills empty columns.
- **Haystack Reserve (`15`):** Central 8-card open pile accepting **any single card** regardless of rank or suit; top card plays to Foundations or Tableau.

---

## 3. Eatscript Implementation Mapping

Defined in [games/freecell.eats](../../../games/freecell.eats): `hstk_deal`, `hstk_layout`, `hstk_eval`, `hstk_pick`, `hstk_drop`, `hstk_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 70`, replay-verified by `solcli`).

---

## 5. References

- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
