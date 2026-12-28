---
id: "two_rings"
name: "Two Rings"
aka: []
family: "Sir Tommy"
ancestor: "sir_tommy"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/sir_tommy.eats"
video: null
---

# Two Rings

> **One-line summary:** Two-deck concentric-ring patience — 8 Sevens build UP in suit to King and 8 Sixes build DOWN in suit to Ace from 8 row-dealt no-build tableau piles, with 1 redeal.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `two_rings` |
| **Family** | Sir Tommy |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; verified seed `2026`)* |
| **Eatscript Source** | [games/sir_tommy.eats](../../../games/sir_tommy.eats) |
| **Play Online** | [Play Two Rings](https://solitaireengine.org/?game=two_rings) |

---

## 1. History & Lineage

*Two Rings* splits two decks down the middle — placing all eight Sevens in an ascending outer ring (`7 → K`) and all eight Sixes in a descending inner ring (`6 → A`) `[PySolFC]`, `[SolSuite]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 standard 52-card decks (104 cards).
- <ZoneRef zones="2-9">Seven-Up Ring (Z2–Z9)</ZoneRef>: 8 pre-placed Sevens in the inner ring; build **UP in suit** to King (7 cards each).
- <ZoneRef zones="10-17">Six-Down Ring (Z10–Z17)</ZoneRef>: 8 pre-placed Sixes in the outer ring; build **DOWN in suit** to Ace (6 cards each).
- <ZoneRef zones="18-25">Tableau (Z18–Z25)</ZoneRef>: 8 no-build piles along the bottom dealt 1 open card each; top cards play directly to either foundation ring.
- <ZoneRef z="0">Stock (Z0)</ZoneRef>: Remaining 80 cards at the center of the rings; deals 1 card onto each of the 8 tableau piles (1 redeal gathers all 8 piles back to Stock).

---

## 3. Eatscript Implementation Mapping

Defined in [games/sir_tommy.eats](../../../games/sir_tommy.eats): `tr_deal`, `tr_eval`, `tr_pick`, `tr_drop`, `tr_stock`, `tr_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 2026`, replay-verified by `solcli`).

---

## 5. References

- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).
