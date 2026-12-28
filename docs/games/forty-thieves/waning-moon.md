---
id: "waning_moon"
name: "Waning Moon"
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

# Waning Moon

> **One-line summary:** Expanded two-deck Forty Thieves variant — 13 × 4 face-up tableau (52 cards dealt), same-suit single-card building, 0 redeals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `waning_moon` |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/forty_thieves.eats](../../../games/forty_thieves.eats) |
| **Play Online** | [Play Waning Moon](https://solitaireengine.org/?game=waning_moon) |

---

## 1. History & Lineage

*Waning Moon* expands *Forty Thieves* from 10 to **13** tableau columns (52 cards dealt face-up, half the double deck), preserving strict same-suit single-card building and a single-pass stock `[WolterSolitaire]`, `[PySolFC]`, `[SolSuite]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 standard 52-card decks (104 cards).
- <ZoneRef z="0">Stock (Z0)</ZoneRef>: 52 cards face-down.
- <ZoneRef z="1">Waste (Z1)</ZoneRef>: Empty.
- <ZoneRef zones="2-9">Foundations (Z2–Z9)</ZoneRef>: 8 empty piles (build up in suit, `A → K`).
- <ZoneRef zones="10-22">Tableau (Z10–Z22)</ZoneRef>: 13 columns × 4 cards each, all dealt face-up (52 cards).

### Play Mechanics
- **Foundations:** Build up in suit from Ace to King.
- **Tableau Build:** Build down in the **same suit**.
- **Group Move:** **Single card** only.
- **Empty Columns:** **Any card** may fill an empty column.
- **Stock / Redeals:** Draw 1 card to Waste; **0 redeals** (single pass).

### Rule Ambiguities & SolEngine Conventions

| Rule Point | Historical / Regional Variations | SolEngine Convention |
| :--- | :--- | :--- |
| Initial deal | 13 × 4 (52 cards — Politaire, PySolFC) vs. 13 × 3 (39 cards — SolSuite) | **13 × 4 (52 cards)** |

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 52 cards; draw 1, 0 redeals |
| `1` | Waste | Single top card playable |
| `2..9` | Foundations | 8 piles, suit-up A → K |
| `10..22` | Tableau | 13 columns × 4 cards, all face-up |

### Callbacks & Shared Helpers
Defined in [games/forty_thieves.eats](../../../games/forty_thieves.eats):
- `eval_heuristic`: `ft_eval_13_ss`
- `can_pick`: `ft_sg_pick_13`
- `can_drop`: `ft_ss_drop_13`
- `on_stock_click`: `ft_on_stock`
- `get_status`: `ft_status`

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (52 cards face-up, 52 in stock).
- **Seed Status:** `verified` (`demo_seed: 2026` replay-verified via `solcli`).

---

## 5. References

- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
