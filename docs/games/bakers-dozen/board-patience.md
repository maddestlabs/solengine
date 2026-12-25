---
id: "board_patience"
name: "Board Patience"
aka: []
family: "Baker's Dozen"
ancestor: "bakers_dozen"
decks: 1
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/bakers_dozen.eats"
video: null
---

# Board Patience

> **One-line summary:** Open single-deck Baker's Dozen cousin with wrapping suit-up foundations from a starter card and 10 open columns building up or down in alternating colors (wrapping A–K).

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `board_patience` |
| **Family** | Baker's Dozen |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/bakers_dozen.eats](../../../games/bakers_dozen.eats) |
| **Play Online** | [Play Board Patience](https://solitaireengine.org/?game=board_patience) |

---

## 1. History & Lineage

*Board Patience* is an open-information, single-deck member of the *Baker's Dozen* family combining Canfield-style wrapping foundations with bidirectional alternating-color tableau building `[PySolFC]`, `[SolSuite]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 1 standard 52-card deck (all 52 cards open, no stock).
- **Foundations (`2..5`):** 1 starter card is dealt to Foundation 1 (`2`), setting `BASE_RANK`; all 4 Foundations build **up in suit wrapping K → A**.
- **Tableau (`6..15`):** 10 open columns — nine columns of 5 cards and one column of 6 cards (51 cards total).

### Play Mechanics
- **Tableau Building:** Build **up or down in alternating colors**, wrapping continuously between Ace and King (single cards only).
- **Empty Spaces:** Any available single card may fill an empty column.

---

## 3. Eatscript Implementation Mapping

Defined in [games/bakers_dozen.eats](../../../games/bakers_dozen.eats): `bp_deal`, `bp_eval`, `bp_pick`, `bp_drop`, `gm_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 9` replay-verified via `solcli`).

---

## 5. References

- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).
