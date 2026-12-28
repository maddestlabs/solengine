---
id: "beehive"
name: "Beehive"
aka: []
family: "Sir Tommy"
ancestor: "sir_tommy"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/sir_tommy.eats"
video: null
---

# Beehive

> **One-line summary:** Classic rank-grouping patience — stack matching ranks in the 6-pile Flower Garden (fed by a 10-card Beehive Reserve and Draw-3 Stock with unlimited redeals); completed 4-of-a-kind sets sweep to the 13 Foundations.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `beehive` |
| **Family** | Sir Tommy |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; verified seed `29`)* |
| **Eatscript Source** | [games/sir_tommy.eats](../../../games/sir_tommy.eats) |
| **Play Online** | [Play Beehive](https://solitaireengine.org/?game=beehive) |

---

## 1. History & Lineage

*Beehive* is a beloved folk rank-collecting patience where players gather quartets in a staggered 6-pile "Flower Garden" around a 10-card "Beehive" reserve `[WolterSolitaire]`, `[PySolFC]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Deck(s):** 1 standard 52-card deck.
- **13 Rank Foundations (`2..14`):** Completed 4-of-a-kind sets sweep here automatically.
- **Beehive Reserve (`15`):** 10 cards (top face-up); plays onto matching ranks or empty Garden piles.
- **Flower Garden (`16..21`):** 6 open piles in a staggered 2×3 honeycomb; stack identical ranks regardless of suit (whole groups move together); any card fills empty piles.
- **Stock (`0`) & Waste (`1`):** 36 cards; Draw 3 to Waste with unlimited redeals.

---

## 3. Eatscript Implementation Mapping

Defined in [games/sir_tommy.eats](../../../games/sir_tommy.eats): `bhv_deal`, `bhv_layout`, `bhv_eval`, `bhv_pick`, `bhv_drop`, `bhv_stock`, `bhv_te`, `bhv_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 29`, replay-verified by `solcli`).

---

## 5. References

- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
