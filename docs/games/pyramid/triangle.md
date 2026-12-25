---
id: "triangle"
name: "Triangle"
aka: ["Inverted Pyramid", "Triangle Pyramid"]
family: "Pyramid"
ancestor: "pyramid"
decks: 1
info_type: "half_open"
mechanic: "clearing"
status: "documented"
eatscript: "../../../games/pyramid.eats"
video: null
---

# Triangle

> **One-line summary:** Inverted 28-card Pyramid — the tableau tapers downward from 7 cards to a single bottom tip, so you must crack the tip first to open the wider upper rows (2 redeals).

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `triangle` |
| **Family** | [Pyramid Family](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `documented` · `implemented` |
| **Eatscript Source** | [games/pyramid.eats](../../../games/pyramid.eats#L783) |
| **Play Online** | [Play Triangle](https://solitaireengine.org/?game=triangle) |

---

## 1. History & Lineage

- **Origin:** A computer-era inverted variant of [Pyramid](./pyramid.md) documented in `[GoodsolPGS]` and `[PySolFC]`, flipping the 7-row triangle upside-down so that play begins from a single bottleneck card instead of 7.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck.
- **Inverted Triangle:** 28 face-up cards tapering downward (`7 → 6 → 5 → 4 → 3 → 2 → 1`). Only the single **bottom tip** is initially uncovered.
- **Stock:** Remaining 24 cards face-down (`stock_deal_mode: "waste_draw_1"`, `max_redeals: 2`).

### Play Mechanics
- Remove any two exposed cards (from the inverted Triangle and/or the Waste top) whose ranks sum to **13**. **Kings** (`13`) clear alone.
- Click Stock to turn 1 card into Waste; up to **2 redeals** are allowed.

### Win & Loss Conditions
- **Victory:** Clear all 28 cards from the inverted Triangle.
- **Loss:** No valid 13-pairs remain and all redeals are exhausted.

---

## 3. Eatscript Implementation Mapping

Defined in [games/pyramid.eats](../../../games/pyramid.eats#L783) (`layout: "grid"`, `tableaus: 29`, `foundations: 1`, `supports_solver: True`) using the shared `p13_*` OBB occlusion helpers.

- **Zones:** `0` = Foundation, `1..28` = Inverted Triangle, `29` = Waste, `30` = Stock.
- **Callbacks:** `tri_deal`, `tri_layout`, `tri_pick`, `tri_drop`, `tri_on_drop`, `tri_can_target`, `tri_on_target`, `tri_click`, `tri_stock`, `tri_demo_step`, `tri_status`, `tri_eval`.

---

## 4. Solver Considerations

- Starting from a single exposed card creates an early opening bottleneck, while once the lower rows fan out the branching factor grows quickly.
- **Seed Status:** `verified` (seed `2026` replay-verified via `solcli.exe`).

---

## 5. References

- `[GoodsolPGS]`, `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
