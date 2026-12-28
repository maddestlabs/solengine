---
id: "primrose"
name: "Primrose"
aka: ["Capuchin"]
family: "Calculation"
ancestor: "senior_wrangler"
decks: 2
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/calculation.eats"
video: null
---

# Primrose

> **One-line summary:** Two-deck open patience (Capuchin) with 8 Reserve-capped suitless wrapping foundations, 8 open piles of 12, and 8 sequential pile-distribution redeals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `primrose` |
| **Also Known As** | Capuchin |
| **Family** | Calculation |
| **Decks** | 2 (104 cards) |
| **Information Model** | Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/calculation.eats](../../../games/calculation.eats) |
| **Play Online** | [Play Primrose](https://solitaireengine.org/?game=primrose) |

---

## 1. History & Lineage

*Primrose* (titled *Capuchin* in `[SolSuite]`) shares the 8×12 layout and left-to-right pile-distribution redeals of [Senior Wrangler](./senior-wrangler.md), replacing modular step foundations with eight Reserve-capped wrapping foundations `[PySolFC]`, `[SolSuite]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 standard 52-card decks (104 cards, all open).
- **8 Cap Reserves (`18..25`):** Dealt 1 face-up card each; each Reserve defines its paired Foundation's starting rank (`Reserve + 1 mod 13`) and must be played as the 13th finishing card of that Foundation.
- **8 Foundations (`2..9`):** Build up by `+1` regardless of suit (wrapping K → A) through 12 tableau cards, then finish with the paired Reserve card.
- **Tableau (`10..17`):** 8 piles × 12 open cards each (no tableau building); up to 8 sequential left-to-right pile-distribution redeals.

---

## 3. Eatscript Implementation Mapping

Defined in [games/calculation.eats](../../../games/calculation.eats): `prm_deal`, `swr_eval`, `prm_pick`, `prm_drop`, `swr_stock`, `swr_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 25` replay-verified via `solcli`).

---

## 5. References

- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).
