---
id: "quadrangle"
name: "Quadrangle"
aka: []
family: "Forty Thieves"
ancestor: "corona"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/forty_thieves.eats"
video: null
---

# Quadrangle

> **One-line summary:** Two-deck Corona variant — 12 × 3 open tableau with a random starter card setting the wrapping foundation base rank and auto-refill spaces.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `quadrangle` |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/forty_thieves.eats](../../../games/forty_thieves.eats) |
| **Play Online** | [Play Quadrangle](https://solitaireengine.org/?game=quadrangle) |

---

## 1. History & Lineage

*Quadrangle* modifies *Corona* by dealing a random starter card to the first foundation pile (Canfield-style) to determine the base rank for all eight foundations, with rank wrapping enabled on both foundations and tableau `[WolterSolitaire]`, `[PySolFC]`, `[SolSuite]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Stock (`0`):** 67 cards face-down.
- **Waste (`1`):** Empty.
- **Foundations (`2..9`):** 8 piles; **1 starter card** is dealt face-up to Foundation `2` to establish `BASE_RANK`. Remaining 7 foundations start empty and accept any card of `BASE_RANK`.
- **Tableau (`10..21`):** 12 columns × 3 cards each, all dealt face-up (36 cards).

### Play Mechanics
- **Foundations:** Build up in suit from `BASE_RANK`, **wrapping K → A**, up to 13 cards per pile.
- **Tableau Build:** Build down in the **same suit**, **wrapping A → K**.
- **Group Move:** **Single card** only.
- **Empty Columns:** **Auto-refill** from Waste (or Stock if Waste is empty); once both Stock and Waste are exhausted, any card may fill an empty column.
- **Stock / Redeals:** Draw 1 card to Waste; **0 redeals** (single pass).

### Rule Ambiguities & SolEngine Conventions

| Rule Point | Historical / Regional Variations | SolEngine Convention |
| :--- | :--- | :--- |
| Foundation base | Dynamic starter card with K → A wrap (Politaire, PySolFC) vs. fixed Ace | **Dynamic starter card** (`foundation_starter_card: True`, `BASE_RANK` badge) |
| Empty spaces | Auto-refill from Waste/Stock | **Auto-refill via `ft_refill_12`** |

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 67 cards; draw 1, 0 redeals |
| `1` | Waste | Single top card playable |
| `2..9` | Foundations | 8 piles; zone `2` starts with random `BASE_RANK` card, suit-up wrap |
| `10..21` | Tableau | 12 columns × 3 cards, all face-up, same-suit wrap |

### Callbacks & Shared Helpers
Defined in [games/forty_thieves.eats](../../../games/forty_thieves.eats):
- `eval_heuristic`: `qd_eval`
- `on_deal`: `qd_deal`
- `can_pick`: `ft_sg_pick_12`
- `can_drop`: `qd_drop`
- `on_stock_click`: `ft_on_stock`
- `on_turn_end`: `ft_refill_12`
- `get_status`: `ft_status`

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (37 cards visible at deal, 67 in stock).
- **Seed Status:** `verified` (`demo_seed: 2026` replay-verified via `solcli`).

---

## 5. References

- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
