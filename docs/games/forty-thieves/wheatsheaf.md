---
id: "wheatsheaf"
name: "Wheatsheaf"
aka: []
family: "Forty Thieves"
ancestor: "forty_thieves"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/forty_thieves.eats"
video: null
---

# Wheatsheaf

> **One-line summary:** Two-deck Congress cousin with 4 Ace-up and 4 King-down foundations pre-seeded at the start, and 8 auto-refilled tableau columns building up or down in suit (wrapping A–K).

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `wheatsheaf` |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/forty_thieves.eats](../../../games/forty_thieves.eats) |
| **Play Online** | [Play Wheatsheaf](https://solitaireengine.org/?game=wheatsheaf) |

---

## 1. History & Lineage

*Wheatsheaf* is a two-deck *Congress* / *Forty Thieves* variant pairing opposing Ace-up and King-down suit foundations with bidirectional, wrapping same-suit tableau columns `[PySolFC]`, `[SolSuite]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Ace Foundations (`2..5`):** Pre-seeded during the deal with one Ace of each suit; build **up in suit** (A → K).
- **King Foundations (`6..9`):** Pre-seeded during the deal with one King of each suit; build **down in suit** (K → A).
- **Tableau (`10..17`):** 8 columns × 1 card each (8 open cards).
- **Stock (`0`) & Waste (`1`):** Remaining 88 cards in Stock; draw 1 card at a time to Waste (0 redeals).

### Play Mechanics
- **Tableau Building:** Build **up or down in the same suit**, wrapping continuously between Ace and King (single cards only).
- **Empty Spaces:** Empty tableau columns automatically refill from the Waste (or Stock if the Waste is empty). Once both Stock and Waste are exhausted, any available single card may fill an empty column.
- **Stock:** Draw 1 card from Stock to Waste; no redeals.

### Rule Ambiguities & SolEngine Conventions
- **Pre-Seeded vs. Empty Foundations:** SolEngine pre-seeds one Ace and one King of each suit into Foundations `2..5` and `6..9` during `ws_deal` (following `[SolSuite]`), making the opposing build directions immediately visible on the board. `[PySolFC]` starts foundations empty and seeds them as Aces and Kings appear.

---

## 3. Eatscript Implementation Mapping

Defined in [games/forty_thieves.eats](../../../games/forty_thieves.eats): `ws_deal`, `ws_eval`, `ft_sg_pick_8`, `ws_drop`, `ft_on_stock`, `ft_refill_8`, `ft_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 20` replay-verified via `solcli`).

---

## 5. References

- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).
