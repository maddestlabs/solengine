---
id: "apophis"
name: "Apophis"
aka: ["Apophis Pyramid", "Three-Waste Pyramid"]
family: "Pyramid"
ancestor: "pyramid"
decks: 1
info_type: "half_open"
mechanic: "clearing"
status: "documented"
eatscript: "../../../games/pyramid.eats"
video: null
---

# Apophis

> **One-line summary:** Classic 28-card Pyramid with three Waste piles — clicking Stock deals 1 card onto each Waste pile, pairing any exposed Pyramid or Waste top cards totaling 13 (2 redeals).

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `apophis` |
| **Family** | [Pyramid Family](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `documented` · `implemented` |
| **Eatscript Source** | [games/pyramid.eats](../../../games/pyramid.eats#L630) |
| **Play Online** | [Play Apophis](https://solitaireengine.org/?game=apophis) |

---

## 1. History & Lineage

- **Origin:** A modern variant of [Pyramid](./pyramid.md) expanding the single Waste pile into **three simultaneous Waste piles**, widely popularized in digital patience collections `[GoodsolPGS]`, `[PySolFC]`. Named after the Egyptian deity of chaos (Apophis / Apep).

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck.
- **Pyramid:** 28 face-up cards dealt in a standard 7-row overlapping triangle (`1 + 2 + 3 + 4 + 5 + 6 + 7`).
- **Waste Piles:** 3 empty Waste piles.
- **Stock:** Remaining 24 cards face-down.

### Play Mechanics
- Remove any two exposed cards (from the Pyramid and/or the top of any of the 3 Waste piles) whose ranks sum to **13** (`A=1, J=11, Q=12`). **Kings** (`13`) clear alone.
- **Stock / Redeals:** Click Stock to deal **1 card onto each of the 3 Waste piles** (`stock_deal_count: 3`). **2 redeals** are allowed (`max_redeals: 2`).

### Win & Loss Conditions
- **Victory:** Clear all 28 cards from the Pyramid.
- **Loss:** No legal pairs remain and all redeals are exhausted.

---

## 3. Eatscript Implementation Mapping

Defined in [games/pyramid.eats](../../../games/pyramid.eats#L630) (`layout: "grid"`, `tableaus: 31`, `foundations: 1`, `supports_solver: True`) using the shared `p13_*` OBB occlusion helpers.

- **Zones:** `0` = Foundation (cleared cards), `1..28` = Pyramid, `29..31` = Three Waste piles, `32` = Stock.
- **Callbacks:** `apo_deal`, `apo_layout`, `apo_pick`, `apo_drop`, `apo_on_drop`, `apo_can_target`, `apo_on_target`, `apo_click`, `apo_stock`, `apo_demo_step`, `apo_status`, `apo_eval`.

---

## 4. Solver Considerations

- Having 3 independent Waste tops dramatically increases pairing flexibility compared to standard Pyramid while keeping 2 redeals bounded.
- **Seed Status:** `verified` (seed `2026` replay-verified via `solcli.exe`).

---

## 5. References

- `[GoodsolPGS]`, `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
