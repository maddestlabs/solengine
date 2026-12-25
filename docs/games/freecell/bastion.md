---
id: "bastion"
name: "Bastion"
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

# Bastion

> **One-line summary:** Fortress with 2 Free Cells — 10 five-card face-up columns plus 2 occupied reserve cells, building up or down in suit one card at a time.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `bastion` |
| **Family** | [FreeCell](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open |
| **Status** | `implemented` *(documented; verified seed `2026`)* |
| **Eatscript Source** | [games/freecell.eats](../../../games/freecell.eats) |
| **Play Online** | [Play Bastion](https://solitaireengine.org/?game=bastion) |

---

## 1. History & Lineage

*Bastion* adds two single-card reserve cells to classic *Fortress*, dramatically improving playability while preserving up-or-down in-suit single-card tableau building `[WolterSolitaire]`, `[PySolFC]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Deck(s):** 1 standard 52-card deck.
- **Free Cells (`0..1`):** 2 single-card cells, each initially dealt 1 face-up card.
- **Foundations (`2..5`):** 4 piles building up in suit A → K.
- **Tableau (`6..15`):** 10 columns × 5 face-up cards (50 cards); build up or down in the same suit (single cards); any card fills empty columns.

---

## 3. Eatscript Implementation Mapping

Defined in [games/freecell.eats](../../../games/freecell.eats): `bast_eval`, `bast_pick`, `bast_drop`, `bast_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 2026`, replay-verified by `solcli`).

---

## 5. References

- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
