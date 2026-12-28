---
id: "midshipman"
name: "Midshipman"
aka: []
family: "Forty Thieves"
ancestor: "maria"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/forty_thieves.eats"
video: null
---

# Midshipman

> **One-line summary:** Two-deck cousin of Maria — 9 × 4 tableau (2 face-down, 2 face-up), building down by any different suit, single-card moves.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `midshipman` |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/forty_thieves.eats](../../../games/forty_thieves.eats) |
| **Play Online** | [Play Midshipman](https://solitaireengine.org/?game=midshipman) |

---

## 1. History & Lineage

*Midshipman* shares the 9×4 tableau footprint of *Maria*, but deals the bottom two cards of each column face-down while relaxing tableau building to **any suit other than the same suit** `[WolterSolitaire]`, `[PySolFC]`, `[SolSuite]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Stock (`0`):** 68 cards face-down.
- **Waste (`1`):** Empty.
- **Foundations (`2..9`):** 8 empty piles (build up in suit, A → K).
- **Tableau (`10..18`):** 9 columns × 4 cards each (**2 face-down, 2 face-up**; 36 cards total).

### Play Mechanics
- **Foundations:** Build up in suit from Ace to King.
- **Tableau Build:** Build down by **any different suit** (any suit except the card being covered).
- **Group Move:** **Single card** only.
- **Empty Columns:** **Any card** may fill an empty column.
- **Stock / Redeals:** Draw 1 card to Waste; **0 redeals** (single pass).

### Rule Ambiguities & SolEngine Conventions

| Rule Point | Historical / Regional Variations | SolEngine Convention |
| :--- | :--- | :--- |
| Tableau build rule | Any different suit (Politaire, PySolFC) vs. alternating colors (SolSuite) | **Any different suit** (`diff_suit` via `ms_drop`) |
| Face-down cards | Bottom 2 cards face-down, top 2 face-up | **2 down, 2 up** (`ms_deal`, auto-flip via `ms_te`) |

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 68 cards; draw 1, 0 redeals |
| `1` | Waste | Single top card playable |
| `2..9` | Foundations | 8 piles, suit-up A → K |
| `10..18` | Tableau | 9 columns × 4 cards (2 down, 2 up) |

### Callbacks & Shared Helpers
Defined in [games/forty_thieves.eats](../../../games/forty_thieves.eats):
- `eval_heuristic`: `ms_eval`
- `on_deal`: `ms_deal`
- `can_pick`: `ft_sg_pick_9`
- `can_drop`: `ms_drop`
- `on_stock_click`: `ft_on_stock`
- `on_turn_end`: `ms_te`
- `get_status`: `ft_status`

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (18 cards face-up, 18 face-down in tableau, 68 in stock).
- **Seed Status:** `verified` (`demo_seed: 17` replay-verified via `solcli`).

---

## 5. References

- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
