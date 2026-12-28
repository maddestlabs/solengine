---
id: "bear_river"
name: "Bear River"
aka: []
family: "Fan"
ancestor: "the_fan"
decks: 1
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/fan.eats"
video: null
---

# Bear River

> **One-line summary:** Classic open 18-fan puzzle arranged in 3 rows of 5 three-card fans plus 3 two-card Holes — build up or down in suit (max 3 cards/pile); only empty Holes may be refilled.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `bear_river` |
| **Family** | [Fan](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open |
| **Status** | `implemented` *(documented; verified seed `34`)* |
| **Eatscript Source** | [games/fan.eats](../../../games/fan.eats) |
| **Play Online** | [Play Bear River](https://solitaireengine.org/?game=bear_river) |

---

## 1. History & Lineage

*Bear River* is a prized open-information fan puzzle combining 3-card pile caps, three refillable "Holes", and a random-base wrapping foundation `[WolterSolitaire]`, `[PySolFC]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Deck(s):** 1 standard 52-card deck.
- **Foundations (`2..5`):** Starter card sets the wrapping base rank for all 4 suits (up in suit, K → A wrap; top cards may return to tableau).
- **15 Standard Fans & 3 Holes (`6..23`):** Arranged in 3 rows of 5 three-card fans + 1 two-card Hole (`11`, `17`, `23`). Build up or down in suit (single cards, max 3 cards per pile). Only empty Holes may be filled by any card; empty standard fans remain empty.

---

## 3. Eatscript Implementation Mapping

Defined in [games/fan.eats](../../../games/fan.eats): `briv_deal`, `briv_layout`, `briv_eval`, `briv_pick`, `briv_drop`, `ffn_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 34`, replay-verified by `solcli`).

---

## 5. References

- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
