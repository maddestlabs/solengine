---
id: "millie"
name: "Millie"
aka: []
family: "Klondike"
ancestor: "giant"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/klondike.eats"
video: null
---

# Millie

> **One-line summary:** Strict two-deck Miss Milligan variant without a reserve pocket — identical to Giant, except only Kings may fill empty columns.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `millie` |
| **Family** | [Klondike](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open *(tableau open; stock face-down)* |
| **Status** | `implemented` *(documented; seed audit pending)* |
| **Eatscript Source** | [games/klondike.eats](../../../games/klondike.eats) |
| **Play Online** | [Play Millie](https://solitaireengine.org/?game=millie) |

---

## 1. History & Lineage

Stricter sibling of [Giant](./giant.md) derived from *Miss Milligan* by removing the reserve pocket while keeping Kings-only empty columns `[WolterSolitaire]`.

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
- **Empty Columns:** **Kings only**.
- **Stock / Redeals:** Clicking Stock deals 1 face-up card onto each of the 8 columns; **0 redeals**.

### Rule Ambiguities & SolEngine Conventions

| Rule Point | Historical / Regional Variations | SolEngine Convention |
| :--- | :--- | :--- |
| Empty columns | Kings only (Millie) vs. any card (Giant) | **Kings only** |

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
- `can_drop`: `millie_can_drop`
- `on_stock_click`: `d8_stock`
- `on_turn_end`: `d8_on_turn_end`
- `get_status`: `d2_status`

---

## 4. Solver Considerations

Shares `d8_*` helpers with Giant; Kings-only empty spaces create a much tighter tactical puzzle.

- **Seed Status:** Currently `placeholder` (`demo_seed: 2026`); awaiting `solcli find millie --write`.

---

## 5. References

- `[WolterSolitaire]` — Millie / Miss Milligan rules. See [REFERENCES.md](../REFERENCES.md).
