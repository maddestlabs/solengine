---
id: "senior_wrangler"
name: "Senior Wrangler"
aka: []
family: "Calculation"
ancestor: "calculation"
decks: 2
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/calculation.eats"
video: null
---

# Senior Wrangler

> **One-line summary:** Two-deck mathematical calculation classic with 8 foundations seeded A–8 building up by +1 through +8 mod 13, 8 open piles of 12, and 8 sequential pile-distribution redeals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `senior_wrangler` |
| **Family** | Calculation |
| **Decks** | 2 (104 cards) |
| **Information Model** | Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/calculation.eats](../../../games/calculation.eats) |
| **Play Online** | [Play Senior Wrangler](https://solitaireengine.org/?game=senior_wrangler) |

---

## 1. History & Lineage

*Senior Wrangler* (named after the top mathematics undergraduate at Cambridge) expands [Calculation](./calculation.md) to two decks with eight modular-step foundations (`+1..+8 mod 13`) and a unique left-to-right pile-distribution redeal `[PySolFC]`, `[SolSuite]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Foundations (`2..9`):** Pre-seeded with one card of each rank `A` through `8`; foundation `k` (`1..8`) builds up regardless of suit by `+k mod 13` (all finishing on Kings, 13 cards each).
- **Tableau (`10..17`):** Remaining 96 cards dealt face-up into 8 piles of 12 (no tableau building; top card of each pile plays to Foundations).
- **Pile Redeals (`0`):** Up to 8 redeals — each click picks up the next tableau pile in left-to-right order (`1..8`) and deals its cards one-by-one onto piles starting from that pile going right (wrapping around).

---

## 3. Eatscript Implementation Mapping

Defined in [games/calculation.eats](../../../games/calculation.eats): `swr_deal`, `swr_eval`, `swr_pick`, `swr_drop`, `swr_stock`, `swr_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 544` replay-verified via `solcli`).

---

## 5. References

- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).
