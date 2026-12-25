---
id: "trusty_twelve"
name: "Trusty Twelve"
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

# Trusty Twelve

> **One-line summary:** Fast foundationless patience — build single cards down regardless of suit across 12 auto-refilling tableau piles until the 40-card Stock is empty.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `trusty_twelve` |
| **Family** | Sir Tommy |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/sir_tommy.eats](../../../games/sir_tommy.eats) |
| **Play Online** | [Play Trusty Twelve](https://solitaireengine.org/?game=trusty_twelve) |

---

## 1. History & Lineage

*Trusty Twelve* is a brisk, foundationless single-deck patience whose sole objective is to drain the 40-card stock by creating empty spaces across twelve downward-building piles `[WolterSolitaire]`, `[PySolFC]`, `[SolSuite]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 1 standard 52-card deck (52 cards).
- **Tableau (`0..11`):** 12 piles × 1 card each, face-up.
- **Stock (`12`):** 40 cards face-down.

### Play Mechanics
- Move single top cards down by 1 rank **regardless of suit** across the 12 tableau piles.
- Whenever a pile becomes empty, it **automatically refills** with 1 face-up card from the Stock.
- **Victory:** Empty the Stock completely (`zone_size(12) == 0`).

---

## 3. Eatscript Implementation Mapping

Defined in [games/sir_tommy.eats](../../../games/sir_tommy.eats): `t12_eval`, `t12_pick`, `t12_drop`, `t12_stock`, `t12_te`, `t12_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 1` replay-verified via `solcli`).

---

## 5. References

- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
