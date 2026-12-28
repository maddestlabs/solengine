---
id: "agnes_sorel"
name: "Agnes Sorel"
aka: ["Agnes I"]
family: "Klondike"
ancestor: "klondike_draw_1"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/klondike.eats"
video: null
---

# Agnes Sorel

> **One-line summary:** Classic Agnes I — 7-column open triangle, dynamic wrapping foundation base rank, same-color building, no filling empty spaces, row-dealt stock.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `agnes_sorel` |
| **Family** | [Klondike](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/klondike.eats](../../../games/klondike.eats) |
| **Play Online** | [Play Agnes Sorel](https://solitaireengine.org/?game=agnes_sorel) |

---

## 1. History & Lineage

*Agnes Sorel* (*Agnes I*) is the austere, no-reserve sister of *Agnes Bernauer* (`agnes`): all 28 tableau cards start face-up, a random starter card sets the wrapping foundation base rank, tableau cards build down in the **same color**, and empty tableau columns cannot be refilled `[SolSuite]`, `[PySolFC]`, `[WolterSolitaire]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 1 standard 52-card deck (52 cards).
- **Stock (`0`):** 23 cards face-down.
- **Foundations (`2..5`):** 4 piles; 1 random starter card is dealt face-up to Foundation `2` to establish `BASE_RANK`.
- **Tableau (`6..12`):** 7 columns dealt 1 to 7 cards (28 cards total, **all face-up**).

### Play Mechanics
- **Foundations:** Build up in suit from `BASE_RANK`, **wrapping K → A** (13 cards per pile).
- **Tableau Build:** Build down in the **same color**, **wrapping A → K**.
- **Group Move:** **Ordered same-color runs** move together.
- **Empty Columns:** **Cannot be filled** (empty columns only receive new cards on a stock row deal).
- **Stock / Redeals:** Deals 1 face-up card onto each of the 7 tableau columns (7, 7, 7, then 2 on the final deal); **0 redeals**.

### Rule Ambiguities & SolEngine Conventions

| Rule Point | Historical / Regional Variations | SolEngine Convention |
| :--- | :--- | :--- |
| Empty spaces | Cannot be filled (Classic Agnes Sorel) vs. relaxed variants allowing spaces to be filled | **Cannot be filled** (`empty_tableau: "none"`) |

---

## 3. Eatscript Implementation Mapping

### Callbacks & Shared Helpers
Defined in [games/klondike.eats](../../../games/klondike.eats):
- `eval_heuristic`: `wh_eval`
- `on_deal`: `as_on_deal`
- `can_pick`: `as_can_pick`
- `can_drop`: `as_can_drop`
- `on_stock_click`: `easthaven_stock`
- `get_status`: `klondike_status`

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 539` replay-verified via `solcli`).

---

## 5. References

- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
