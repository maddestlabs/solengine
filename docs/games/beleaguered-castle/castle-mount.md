---
id: "castle_mount"
name: "Castle Mount"
aka: []
family: "Beleaguered Castle"
ancestor: "beleaguered_castle"
decks: 3
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/beleaguered_castle.eats"
video: null
---

# Castle Mount

> **One-line summary:** Grand three-deck Beleaguered Castle with 12 pre-seeded Ace Foundations and 12 open columns of 12 cards building down regardless of suit with movable same-suit runs.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `castle_mount` |
| **Family** | [Beleaguered Castle](./README.md) |
| **Decks** | 3 (156 cards) |
| **Information Model** | Open |
| **Status** | `implemented` *(documented; verified seed `167`)* |
| **Eatscript Source** | [games/beleaguered_castle.eats](../../../games/beleaguered_castle.eats) |
| **Play Online** | [Play Castle Mount](https://solitaireengine.org/?game=castle_mount) |

---

## 1. History & Lineage

- **Inventor:** Thomas Warfield (created for *Pretty Good Solitaire*) `[GoodsolPGS]`.
*Castle Mount* scales [Beleaguered Castle](./beleaguered-castle.md) up to three full decks (156 cards) and allows moving descending same-suit sequences together `[WolterSolitaire]`, `[PySolFC]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Deck(s):** 3 standard 52-card decks (156 cards).
- **Foundations (`2..13`):** All 12 Aces pre-placed; build up in suit A → K.
- **Tableau (`14..25`):** 12 open columns × 12 cards (144 cards); build down regardless of suit; same-suit descending runs move together; any card fills empty columns.

---

## 3. Eatscript Implementation Mapping

Defined in [games/beleaguered_castle.eats](../../../games/beleaguered_castle.eats): `cmnt_deal`, `cmnt_eval`, `cmnt_pick`, `cmnt_drop`, `cmnt_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 167`, replay-verified by `solcli`).

---

## 5. References

- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
