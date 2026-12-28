---
id: "super_challenge_freecell"
name: "Super Challenge FreeCell"
aka: []
family: "FreeCell"
ancestor: "challenge_freecell"
decks: 1
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/freecell.eats"
video: null
---

# Super Challenge FreeCell

> **One-line summary:** Thomas Warfield's extreme FreeCell variant combining Challenge FreeCell's buried Aces and Twos with Kings-only empty columns.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `super_challenge_freecell` |
| **Family** | [FreeCell](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open |
| **Status** | `implemented` *(documented; verified seed `2026`)* |
| **Eatscript Source** | [games/freecell.eats](../../../games/freecell.eats) |
| **Play Online** | [Play Super Challenge FreeCell](https://solitaireengine.org/?game=super_challenge_freecell) |

---

## 1. History & Lineage

Invented by Thomas Warfield as an escalated sibling of [Challenge FreeCell](./challenge-freecell.md), *Super Challenge FreeCell* buries every Ace and Two at the base of the tableau and restricts empty columns to Kings `[WolterSolitaire]`, `[PySolFC]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Deck(s):** 1 standard 52-card deck.
- **Free Cells (`0..3`):** 4 empty single-card cells.
- **Foundations (`4..7`):** 4 piles building up in suit A → K.
- **Tableau (`8..15`):** 8 face-up columns (`[7, 7, 7, 7, 6, 6, 6, 6]`), with one Ace or Two placed at the bottom (index `0`) of each column; build down in alternating colors with FreeCell supermoves; only Kings may fill empty columns.

---

## 3. Eatscript Implementation Mapping

Defined in [games/freecell.eats](../../../games/freecell.eats): `chfc_deal`, `freecell_eval`, `freecell_pick`, `forecell_drop`, `fc4_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 2026`, replay-verified by `solcli`).

---

## 5. References

- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
