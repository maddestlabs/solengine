---
id: "peek"
name: "Peek"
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

# Peek

> **One-line summary:** Open-reserve variant of Osmosis — all 4 reserve piles of 4 cards start face-up so you can plan your suit order ahead of time.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `peek` |
| **Family** | Osmosis |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/osmosis.eats](../../../games/osmosis.eats) |
| **Play Online** | [Play Peek](https://solitaireengine.org/?game=peek) |

---

## 1. History & Lineage

*Peek* is the open-reserve sibling of [Osmosis](./osmosis.md): dealing all sixteen reserve cards face-up turns Osmosis's blind reserve digs into a tactical planning puzzle `[PySolFC]`, `[SolSuite]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 1 standard 52-card deck.
- **Foundations (`0..3`):** 1 starter card is dealt to Foundation 1 (`0`), setting its suit and the shared base rank (`BASE_RANK`) for Foundations 2–4.
- **Reserve Piles (`4..7`):** 4 piles of 4 cards each (16 cards), **all dealt face-up**; only the top card of each pile is playable.
- **Stock (`9`) & Waste (`8`):** Remaining 35 cards in Stock; Draw 3 to Waste with unlimited redeals.

### Play Mechanics
- Identical to [Osmosis](./osmosis.md): Foundation 1 accepts any card of its suit; Foundations 2–4 start with the shared base rank and accept any card of their suit whose rank already appears in the row above.

---

## 3. Eatscript Implementation Mapping

Defined in [games/osmosis.eats](../../../games/osmosis.eats): `peek_deal`, `osm_eval`, `osm_pick`, `osm_drop`, `osm_stock`, `osm_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 48` replay-verified via `solcli`).

---

## 5. References

- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).
