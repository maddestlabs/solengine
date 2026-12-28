---
id: "giant"
name: "Giant"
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

# Giant

> **One-line summary:** Two-deck Miss Milligan variant without a reserve pocket — 8 open columns dealt a row of 8 at a time, any card fills empty spaces.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `giant` |
| **Family** | [Klondike](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open *(tableau open; stock face-down)* |
| **Status** | `implemented` *(documented; seed audit pending)* |
| **Eatscript Source** | [games/klondike.eats](../../../games/klondike.eats) |
| **Play Online** | [Play Giant](https://solitaireengine.org/?game=giant) |

---

## 1. History & Lineage

Streamlined relative of *Miss Milligan* that drops the reserve pocket ("weaving") and allows any card into empty spaces `[BVSSolitaire]`, `[WolterSolitaire]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Stock (`0`):** 96 cards face-down (12 deals of 8).
- **Waste (`1`):** Unused *(allocated by generic `columns` layout)*.
- **Foundations (`2..9`):** 8 empty piles.
- **Tableau (`10..17`):** 8 columns of 1 face-up card each (`[1×8]` = 8 cards).

### Play Mechanics
- **Foundations:** Build up in suit from Ace to King.
- **Tableau Build:** Down in **alternating colors**.
- **Group Move:** Single cards or alternating-color runs.
- **Empty Columns:** **Any card or run**.
- **Stock / Redeals:** Clicking Stock deals 1 face-up card onto each of the 8 columns (12 deals of 8); **0 redeals**.

### Rule Ambiguities & SolEngine Conventions

| Rule Point | Historical / Regional Variations | SolEngine Convention |
| :--- | :--- | :--- |
| Empty columns | Any card (Giant) vs. Kings only (Millie) | **Any card or run** |

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 96 cards; deals 8 across tableau |
| `1` | Waste *(unused)* | Empty |
| `2..9` | Foundations | 8 piles, suit-up A→K |
| `10..17` | Tableau | 8 columns (`1×8`), all face-up |

### Callbacks & Shared Helpers
Defined in [games/klondike.eats](../../../games/klondike.eats):
- `eval_heuristic`: `d8_eval`
- `can_pick`: `d8_can_pick`
- `can_drop`: `giant_can_drop`
- `on_stock_click`: `d8_stock`
- `on_turn_end`: `d8_on_turn_end`
- `get_status`: `d2_status`

---

## 4. Solver Considerations

No hidden tableau cards; 12 row-deals introduce bursts of 8 cards at once. Any-card empty spaces make Giant substantially easier than Millie.

- **Seed Status:** Currently `placeholder` (`demo_seed: 2026`); awaiting `solcli find giant --write`.

---

## 5. References

- `[BVSSolitaire]` — Giant rules reference. See [REFERENCES.md](../REFERENCES.md).
- `[WolterSolitaire]` — Giant / Miss Milligan comparison. See [REFERENCES.md](../REFERENCES.md).
