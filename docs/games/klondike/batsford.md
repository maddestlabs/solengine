---
id: "batsford"
name: "Batsford"
aka: []
family: "Klondike"
ancestor: "klondike_draw_1"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/klondike.eats"
video: null
---

# Batsford

> **One-line summary:** Challenging two-deck Klondike (10-column triangle, Draw 1, 0 redeals) featuring a dedicated reserve pile that holds up to 3 Kings.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `batsford` |
| **Family** | [Klondike](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed audit pending)* |
| **Eatscript Source** | [games/klondike.eats](../../../games/klondike.eats) |
| **Play Online** | [Play Batsford](https://solitaireengine.org/?game=batsford) |

---

## 1. History & Lineage

Classic difficult two-deck Klondike variant known for its 3-King reserve pile `[Parlett1979]`, `[BVSSolitaire]`, `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Stock (`0`):** 49 cards face-down.
- **Waste (`1`):** Empty.
- **Foundations (`2..9`):** 8 empty piles.
- **Tableau (`10..19`):** 10 columns (`[1..10]` = 55 cards), top card face-up.
- **King Reserve (`20`):** Starts empty; holds up to **3 Kings**.

### Play Mechanics
- **Foundations:** Build up in suit from Ace to King.
- **Tableau Build:** Down in **alternating colors**; **Kings only** to empty spaces.
- **King Reserve:** Single Kings may be placed onto zone `20` (up to 3 total); the top King is playable back to the tableau or foundation.
- **Stock / Redeals:** Draw 1 to Waste; **0 redeals** (1 pass).

### Rule Ambiguities & SolEngine Conventions

| Rule Point | Historical / Regional Variations | SolEngine Convention |
| :--- | :--- | :--- |
| King reserve capacity | 3 Kings (standard) | **3 Kings** (`K-RES: N/3` badge on zone `20`) |

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 49 cards; Draw 1, 0 redeals |
| `1` | Waste | Top card playable |
| `2..9` | Foundations | 8 piles, suit-up A→K |
| `10..19` | Tableau | 10 columns (`1..10`), top face-up |
| `20` | King Reserve | Holds up to 3 Kings (`tableaus: 11`) |

### Callbacks & Shared Helpers
Defined in [games/klondike.eats](../../../games/klondike.eats):
- `eval_heuristic`: `d10_eval`
- `on_deal`: `bat_on_deal`
- `can_pick`: `bat_can_pick`
- `can_drop`: `bat_can_drop`
- `on_stock_click`: `wh_stock`
- `on_turn_end`: `bat_on_turn_end`
- `get_status`: `d2_status`

---

## 4. Solver Considerations

Very low win rate (single pass across 104 cards); parking a King to uncover a buried column is the main use of the reserve.

- **Seed Status:** Currently `placeholder` (`demo_seed: 2026`); awaiting `solcli find batsford --write`.

---

## 5. References

- `[Parlett1979]` — Batsford rules. See [REFERENCES.md](../REFERENCES.md).
- `[BVSSolitaire]` — Batsford reference. See [REFERENCES.md](../REFERENCES.md).
- `[GoodsolPGS]` — Batsford reference. See [REFERENCES.md](../REFERENCES.md).
