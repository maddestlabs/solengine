---
id: "needle"
name: "Needle"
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

# Needle

> **One-line summary:** Open U-shaped patience with a pre-empty center column and an 8-card central Needle Reserve (holds up to 18 cards of any rank/suit), building down in alternating colors.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `needle` |
| **Family** | [FreeCell](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open |
| **Status** | `implemented` *(documented & seed verified)* |
| **Eatscript Source** | [games/freecell.eats](../../../games/freecell.eats) |
| **Play Online** | [Play Needle](https://solitaireengine.org/?game=needle) |

---

## 1. History & Lineage

*Needle* is the foundational U-shaped open reserve patience that inspired [Haystack](./haystack.md) and [Pitchfork](./pitchfork.md) `[WolterSolitaire]`, `[PySolFC]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Deck(s):** 1 standard 52-card deck.
- **Foundations (`2..5`):** 4 piles building up in suit A → K.
- **U-Shaped Tableau (`6..14`):** 9 open columns dealt `[8, 6, 4, 4, 0, 4, 4, 6, 8]` (center starts empty); build down alternating colors (single cards); any card fills empty spaces.
- **Needle Reserve (`15`):** 8 open cards; accepts any single card regardless of suit or rank (up to 18 cards); top card plays to Foundations or Tableau.

---

## 3. Eatscript Implementation Mapping

Defined in [games/freecell.eats](../../../games/freecell.eats): `ndl_deal`, `ndl_drop`, `hstk_layout`, `hstk_eval`, `hstk_pick`, `hstk_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (replay-verified solvable seed: `132`).

---

## 5. References

- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
