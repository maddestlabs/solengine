---
id: "whitehead"
name: "Whitehead"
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

# Whitehead

> **One-line summary:** Open-tableau Klondike built down in the same color, with only same-suit runs moving together and any card filling empty spaces.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `whitehead` |
| **Family** | [Klondike](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open *(tableau fully face-up; stock face-down)* |
| **Status** | `implemented` *(documented; seed audit pending)* |
| **Eatscript Source** | [games/klondike.eats](../../../games/klondike.eats) |
| **Play Online** | [Play Whitehead](https://solitaireengine.org/?game=whitehead) |

---

## 1. History & Lineage

A classic Klondike cousin cataloged in 20th-century patience references `[MoreheadMottSmith1949]`, `[Parlett1979]`. Unlike standard Klondike, all 28 tableau cards start face-up and build by **same color** rather than alternating color.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Stock (`0`):** 24 cards face-down.
- **Waste (`1`):** Empty.
- **Foundations (`2..5`):** 4 empty piles.
- **Tableau (`6..12`):** 7 columns (`[1, 2, 3, 4, 5, 6, 7]` = 28 cards), **all face-up**.

### Play Mechanics
- **Foundations:** Build up in suit from Ace to King.
- **Tableau Build:** Down in **same color** (no wrapping).
- **Group Move:** Single cards or descending **same-suit** runs.
- **Empty Columns:** Any card or legal same-suit run.
- **Stock / Redeals:** Draw 1 to Waste; **0 redeals** (1 pass).

### Rule Ambiguities & SolEngine Conventions

| Rule Point | Historical / Regional Variations | SolEngine Convention |
| :--- | :--- | :--- |
| Redeals | 0 redeals (classic) vs. unlimited (relaxed) | **0 redeals** (1 pass) |
| Group move | Same-suit runs only vs. same-color runs | **Same-suit runs only** |

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 24 cards; Draw 1, 0 redeals |
| `1` | Waste | Top card playable |
| `2..5` | Foundations | Suit-up A→K |
| `6..12` | Tableau | 7 columns (`1..7`), all face-up |

### Callbacks & Shared Helpers
Defined in [games/klondike.eats](../../../games/klondike.eats):
- `eval_heuristic`: `wh_eval`
- `can_pick`: `wh_can_pick`
- `can_drop`: `wh_can_drop`
- `on_stock_click`: `wh_stock`
- `on_turn_end`: `klondike_on_turn_end`
- `get_status`: `klondike_status`

---

## 4. Solver Considerations

Because all 28 tableau cards start face-up, `wh_eval` sets the hidden-card penalty to `0`. Separating same-color mixed-suit pairs into pure same-suit runs is the main tactical hurdle.

- **Seed Status:** Currently `placeholder` (`demo_seed: 2026`); awaiting `solcli find whitehead --write`.

---

## 5. References

- `[MoreheadMottSmith1949]` — Whitehead rules. See [REFERENCES.md](../REFERENCES.md).
- `[Parlett1979]` — Klondike-family classification. See [REFERENCES.md](../REFERENCES.md).
- `[GoodsolPGS]` — Standard digital rules confirmation. See [REFERENCES.md](../REFERENCES.md).
