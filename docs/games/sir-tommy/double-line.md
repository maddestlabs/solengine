---
id: "double_line"
name: "Double Line"
aka: []
family: "Sir Tommy"
ancestor: "grandfather"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/sir_tommy.eats"
video: null
---

# Double Line

> **One-line summary:** Strict single-pass sibling of Grandfather (Sly Fox family) — 4 Ace-up and 4 King-down suit foundations, 20 two-card-max auto-refilling tableau piles, Draw 1, 0 redeals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `double_line` |
| **Family** | Sir Tommy |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/sir_tommy.eats](../../../games/sir_tommy.eats) |
| **Play Online** | [Play Double Line](https://solitaireengine.org/?game=double_line) |

---

## 1. History & Lineage

*Double Line* is the unforgiving single-pass (0-redeal) counterpart to [Grandfather](./grandfather.md) in the *Sly Fox* / *Numerica* lineage `[PySolFC]`, `[SolSuite]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Foundations Up (`2..5`):** 4 empty piles; build **up in suit** (A → K).
- **Foundations Down (`6..9`):** 4 empty piles; build **down in suit** (K → A).
- **Tableau (`10..29`):** 20 piles dealt 1 face-up card each (max 2 cards per pile); Waste cards may be parked on any pile with fewer than 2 cards; emptied piles auto-refill from Waste/Stock.
- **Stock (`0`) & Waste (`1`):** Remaining 84 cards in Stock; Draw 1 to Waste, 0 redeals.

---

## 3. Eatscript Implementation Mapping

Defined in [games/sir_tommy.eats](../../../games/sir_tommy.eats): `gf_deal`, `gf_eval`, `gf_pick`, `gf_drop`, `dl_stock`, `gf_te`, `gf_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 33` replay-verified via `solcli`).

---

## 5. References

- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).
