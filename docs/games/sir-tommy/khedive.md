---
id: "khedive"
name: "Khedive"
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

# Khedive

> **One-line summary:** Two-deck pyramid-display patience with 25 open tableau cards (1-3-5-7-9), no tableau building, and automatic refilling from Waste or Stock into 8 suit-up foundations.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `khedive` |
| **Family** | Sir Tommy |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/sir_tommy.eats](../../../games/sir_tommy.eats) |
| **Play Online** | [Play Khedive](https://solitaireengine.org/?game=khedive) |

---

## 1. History & Lineage

*Khedive* deals 25 face-up tableau cards (traditionally arranged in five rows of `1, 3, 5, 7, 9`) with no tableau building and immediate auto-refilling from the Waste or Stock `[PySolFC]`, `[SolSuite]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Tableau (`10..34`):** 25 open single-card slots; no building on the tableau; emptied slots immediately refill from the Waste (or Stock if Waste is empty).
- **Foundations (`2..9`):** 8 empty piles; build up in suit from Ace to King.
- **Stock (`0`) & Waste (`1`):** Remaining 79 cards in Stock; Draw 1 to Waste, 0 redeals.

---

## 3. Eatscript Implementation Mapping

Defined in [games/sir_tommy.eats](../../../games/sir_tommy.eats): `khd_eval`, `khd_pick`, `khd_drop`, `dl_stock`, `khd_te`, `gf_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 2026` replay-verified via `solcli`).

---

## 5. References

- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).
