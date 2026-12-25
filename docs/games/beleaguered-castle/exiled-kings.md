---
id: "exiled_kings"
name: "Exiled Kings"
aka: []
family: "Beleaguered Castle"
ancestor: "beleaguered_castle"
decks: 1
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/beleaguered_castle.eats"
video: null
---

# Exiled Kings

> **One-line summary:** Harder Beleaguered Castle variant with 4 pre-placed Aces, 8 open six-card columns building down regardless of suit, and Kings-only empty columns.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `exiled_kings` |
| **Family** | [Beleaguered Castle](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open |
| **Status** | `implemented` *(documented; verified seed `29`)* |
| **Eatscript Source** | [games/beleaguered_castle.eats](../../../games/beleaguered_castle.eats) |
| **Play Online** | [Play Exiled Kings](https://solitaireengine.org/?game=exiled_kings) |

---

## 1. History & Lineage

*Exiled Kings* tightens [Beleaguered Castle](./beleaguered-castle.md) by restricting empty tableau spaces to Kings only while permitting top foundation cards to return to the tableau `[WolterSolitaire]`, `[PySolFC]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Deck(s):** 1 standard 52-card deck.
- **Foundations (`2..5`):** 4 Aces pre-placed; build up in suit A → K (top cards may return to tableau).
- **Tableau (`6..13`):** 8 open columns × 6 cards (48 cards); build down regardless of suit (single cards); only Kings may fill empty spaces.

---

## 3. Eatscript Implementation Mapping

Defined in [games/beleaguered_castle.eats](../../../games/beleaguered_castle.eats): `exk_deal`, `exk_pick`, `exk_drop`, `selc_eval`, `selc_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 29`, replay-verified by `solcli`).

---

## 5. References

- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
