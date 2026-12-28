---
id: "nine_across"
name: "Nine Across"
aka: []
family: "Klondike"
ancestor: "klondike_draw_1"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/klondike.eats"
video: null
---

# Nine Across

> **One-line summary:** 9-column wrapping Klondike (45 dealt, 7 in stock) where the first card played to a Foundation chooses the base rank for all four.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `nine_across` |
| **Family** | [Klondike](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed audit pending)* |
| **Eatscript Source** | [games/klondike.eats](../../../games/klondike.eats) |
| **Play Online** | [Play Nine Across](https://solitaireengine.org/?game=nine_across) |

---

## 1. History & Lineage

A modern/20th-century single-deck Klondike variant combining a 9-column triangle with Canfield-style wrapping and player-chosen foundation base rank `[SolitaireForever2]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Stock (`0`):** 7 cards face-down.
- **Waste (`1`):** Empty.
- **Foundations (`2..5`):** 4 empty piles.
- **Tableau (`6..14`):** 9 columns (`[1..9]` = 45 cards), top card face-up.

### Play Mechanics
- **Foundations:** First card played to any Foundation sets the **base rank** for all four. Build up in suit, **wrapping K→A**.
- **Tableau Build:** Down in **alternating colors**, **wrapping A→K**.
- **Group Move:** Single cards or alternating-color wrapping runs.
- **Empty Columns:** Any card before the base rank is set; once set, only **one rank below the base rank** (wrapping).
- **Stock / Redeals:** Draw 1 to Waste; **unlimited redeals**.

### Rule Ambiguities & SolEngine Conventions

| Rule Point | Historical / Regional Variations | SolEngine Convention |
| :--- | :--- | :--- |
| Base rank selection | First card played to foundation | **First card played** (computed dynamically via `kv_base_rank`, 100% undo-safe) |
| Empty columns | Any card vs. `base - 1` | **`base - 1`** once base is set `[SolitaireForever2]` |

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 7 cards; Draw 1, unlimited redeals |
| `1` | Waste | Top card playable |
| `2..5` | Foundations | Dynamic base, suit-up wrapping |
| `6..14` | Tableau | 9 columns (`1..9`), top face-up |

### Callbacks & Shared Helpers
Defined in [games/klondike.eats](../../../games/klondike.eats):
- `eval_heuristic`: `na_eval`
- `can_pick`: `na_can_pick`
- `can_drop`: `na_can_drop`
- `on_stock_click`: `k1_stock`
- `on_turn_end`: `na_on_turn_end`
- `get_status`: `klondike_status`

---

## 4. Solver Considerations

Choosing the right starting base rank (e.g. a rank whose `base - 1` cards are accessible) is the decisive early decision; `kv_base_rank` reads `card_rank(f, 0)` directly so undo/search never drifts.

- **Seed Status:** Currently `placeholder` (`demo_seed: 2026`); awaiting `solcli find nine_across --write`.

---

## 5. References

- `[SolitaireForever2]` — Nine Across rules reference. See [REFERENCES.md](../REFERENCES.md).
