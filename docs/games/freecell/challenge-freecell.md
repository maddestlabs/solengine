---
id: "challenge_freecell"
name: "Challenge FreeCell"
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

# Challenge FreeCell

> **One-line summary:** Thomas Warfield's tougher FreeCell deal in which all four Aces and four Twos are buried at the very bottom of the 8 tableau columns.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `challenge_freecell` |
| **Family** | [FreeCell](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open |
| **Status** | `implemented` *(documented; verified seed `21`)* |
| **Eatscript Source** | [games/freecell.eats](../../../games/freecell.eats) |
| **Play Online** | [Play Challenge FreeCell](https://solitaireengine.org/?game=challenge_freecell) |

---

## 1. History & Lineage

Invented by Thomas Warfield, *Challenge FreeCell* keeps standard [FreeCell](./freecell.md) movement rules intact while burying all eight Aces and Twos at the base of the eight columns `[WolterSolitaire]`, `[PySolFC]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Deck(s):** 1 standard 52-card deck.
- **Free Cells (`0..3`):** 4 empty single-card cells.
- **Foundations (`4..7`):** 4 piles building up in suit A → K.
- **Tableau (`8..15`):** 8 face-up columns (`[7, 7, 7, 7, 6, 6, 6, 6]`), with one Ace or Two placed at the bottom (index `0`) of each column; build down in alternating colors with FreeCell supermoves; any card fills empty columns.

---

## 3. Eatscript Implementation Mapping

Defined in [games/freecell.eats](../../../games/freecell.eats): `chfc_deal`, `freecell_eval`, `freecell_pick`, `freecell_drop`, `fc4_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 21`, replay-verified by `solcli`).

---

## 5. References

- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
