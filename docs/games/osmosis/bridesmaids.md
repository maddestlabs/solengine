---
id: "bridesmaids"
name: "Bridesmaids"
aka: []
family: "Osmosis"
ancestor: "osmosis"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/osmosis.eats"
video: null
---

# Bridesmaids

> **One-line summary:** Streamlined reserve-free Osmosis — draw 3 from Stock with unlimited redeals and build 4 suit foundations where each lower row may only add ranks already present above it.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `bridesmaids` |
| **Family** | Osmosis |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/osmosis.eats](../../../games/osmosis.eats) |
| **Play Online** | [Play Bridesmaids](https://solitaireengine.org/?game=bridesmaids) |

---

## 1. History & Lineage

*Bridesmaids* simplifies [Osmosis](./osmosis.md) by removing the four reserve piles entirely, leaving a brisk Stock-and-Waste Draw-3 puzzle governed purely by Osmosis's cascading rank-permission rule `[PySolFC]`, `[SolSuite]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 1 standard 52-card deck.
- **Foundations (`0..3`):** 1 starter card is dealt to Foundation 1 (`0`), setting its suit and the shared base rank (`BASE_RANK`) for Foundations 2–4.
- **Stock (`9`) & Waste (`8`):** Remaining 51 cards in Stock; Draw 3 to Waste with unlimited redeals.

### Play Mechanics
- **Foundation 1:** Accepts any card of its suit in any order.
- **Foundations 2–4:** Each starts with the shared base rank of a remaining suit and may only accept a card of its suit whose rank is already present in the foundation immediately above it.

---

## 3. Eatscript Implementation Mapping

Defined in [games/osmosis.eats](../../../games/osmosis.eats): `bm_deal`, `osm_eval`, `osm_pick`, `osm_drop`, `osm_stock`, `osm_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 2026` replay-verified via `solcli`).

---

## 5. References

- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).
