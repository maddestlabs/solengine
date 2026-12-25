---
id: "agnes"
name: "Agnes"
aka: ["Agnes Bernauer"]
family: "Klondike"
ancestor: "klondike_draw_1"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/klondike.eats"
video: null
---

# Agnes

> **One-line summary:** Agnes Bernauer — open 7-column Klondike triangle, dynamic wrapping foundation base rank, and 7 reserve piles fed from the stock.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `agnes` |
| **Family** | [Klondike](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open *(tableau open; stock face-down)* |
| **Status** | `implemented` *(documented; seed audit pending)* |
| **Eatscript Source** | [games/klondike.eats](../../../games/klondike.eats) |
| **Play Online** | [Play Agnes](https://solitaireengine.org/?game=agnes) |

---

## 1. History & Lineage

Classic patience variant (specifically **Agnes Bernauer**, named by Dalton; distinct from the stricter same-color **Agnes Sorel**) `[Parlett1979]`, `[GoodsolPGS]`, `[WolterSolitaire]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Stock (`0`):** 16 cards face-down (after `on_deal` places the 17th card onto Foundation `2` as the starter base).
- **Waste (`1`):** Unused.
- **Foundations (`2..5`):** 4 piles; Foundation `2` begins with 1 starter card setting `BASE_RANK`.
- **Tableau (`6..12`):** 7 columns (`[1..7]` = 28 cards), **all face-up**.
- **Reserve Piles (`13..19`):** 7 piles of 1 face-up card each (`[1×7]` = 7 cards), badged `RES`.

### Play Mechanics
- **Foundations:** Build up in suit from `BASE_RANK`, **wrapping K→A**.
- **Tableau Build:** Down in **alternating colors**, **wrapping A→K**.
- **Group Move:** Single cards or alternating-color wrapping runs.
- **Empty Tableau:** Only **one rank below `BASE_RANK`** (wrapping).
- **Reserve Piles:** Top card of each pile is playable; cards cannot be placed onto reserves manually. Clicking Stock deals 1 face-up card onto each of the 7 reserve piles (`7 + 7 + 2 = 16`); **0 redeals**.

### Rule Ambiguities & SolEngine Conventions

| Rule Point | Historical / Regional Variations | SolEngine Convention |
| :--- | :--- | :--- |
| Agnes Bernauer vs. Sorel | Bernauer builds alt-color with `base - 1` empty spaces; Sorel builds same-color with no empty fills | **Agnes Bernauer** (canonical `agnes` entry) |
| Tableau visibility | All face-up (standard Agnes) | **All face-up** |

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 16 cards; deals across `13..19` (`7+7+2`) |
| `1` | Waste *(unused)* | Empty |
| `2..5` | Foundations | Dynamic base, suit-up wrapping |
| `6..12` | Tableau | 7 columns (`1..7`), all face-up |
| `13..19` | Reserve | 7 reserve piles (`1×7`), top playable |

### Callbacks & Shared Helpers
Defined in [games/klondike.eats](../../../games/klondike.eats):
- `eval_heuristic`: `ag_eval`
- `on_deal`: `ag_on_deal`
- `can_pick`: `ag_can_pick`
- `can_drop`: `ag_can_drop`
- `on_stock_click`: `ag_stock`
- `on_turn_end`: `ag_on_turn_end`
- `get_status`: `klondike_status`

---

## 4. Solver Considerations

Requires the `solitaire_board.cpp:783` `!hasScriptHooks()` guard so `tableaus: 14` routes to the generic `columns` layout instead of the 4-foundation fan grid.

- **Seed Status:** Currently `placeholder` (`demo_seed: 2026`); awaiting `solcli find agnes --write`.

---

## 5. References

- `[Parlett1979]` — Agnes Bernauer & Sorel. See [REFERENCES.md](../REFERENCES.md).
- `[GoodsolPGS]` — Agnes Bernauer rules. See [REFERENCES.md](../REFERENCES.md).
- `[WolterSolitaire]` — Agnes solver notes. See [REFERENCES.md](../REFERENCES.md).
