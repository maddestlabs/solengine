---
id: "forty_and_eight"
name: "Forty and Eight"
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

# Forty and Eight

> **One-line summary:** Two-deck Forty Thieves sibling — 8 × 5 open tableau, same-suit single-card building, and 1 redeal (2 stock passes).

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `forty_and_eight` |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/forty_thieves.eats](../../../games/forty_thieves.eats) |
| **Play Online** | [Play Forty and Eight](https://solitaireengine.org/?game=forty_and_eight) |

---

## 1. History & Lineage

*Forty and Eight* rearranges *Forty Thieves*' 40 open tableau cards from 10 columns of 4 into **8 columns of 5** (alongside 8 foundations), offsetting the narrower tableau by granting **1 redeal** (two passes through the stock) `[WolterSolitaire]`, `[PySolFC]`, `[SolSuite]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Stock (`0`):** 64 cards face-down.
- **Waste (`1`):** Empty.
- **Foundations (`2..9`):** 8 empty piles (build up in suit, A → K).
- **Tableau (`10..17`):** 8 columns × 5 cards each, all dealt face-up (40 cards).

### Play Mechanics
- **Foundations:** Build up in suit from Ace to King.
- **Tableau Build:** Build down in the **same suit**.
- **Group Move:** **Single card** only.
- **Empty Columns:** **Any card** may fill an empty column.
- **Stock / Redeals:** Draw 1 card to Waste; **1 redeal** (2 passes through the stock).

### Rule Ambiguities & SolEngine Conventions

| Rule Point | Historical / Regional Variations | SolEngine Convention |
| :--- | :--- | :--- |
| Redeals | 1 redeal / 2 passes (Politaire, PySolFC) vs. 0 redeals (SolSuite) | **1 redeal (2 passes)** via `f8_stock` |

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 64 cards; draw 1, 1 redeal (`REDEALS` stat) |
| `1` | Waste | Single top card playable |
| `2..9` | Foundations | 8 piles, suit-up A → K |
| `10..17` | Tableau | 8 columns × 5 cards, all face-up |

### Callbacks & Shared Helpers
Defined in [games/forty_thieves.eats](../../../games/forty_thieves.eats):
- `eval_heuristic`: `f8_eval`
- `on_deal`: `f8_deal`
- `can_pick`: `ft_sg_pick_8`
- `can_drop`: `f8_drop`
- `on_stock_click`: `f8_stock`
- `get_status`: `ft_status`

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (40 cards face-up, 64 in stock).
- **Seed Status:** `verified` (`demo_seed: 9` replay-verified via `solcli`).

---

## 5. References

- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
