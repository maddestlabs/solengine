---
id: "relaxed_pyramid"
name: "Relaxed Pyramid"
aka: ["Easy Pyramid"]
family: "Pyramid"
ancestor: "pyramid"
decks: 1
info_type: "half_open"
mechanic: "clearing"
status: "documented"
eatscript: "../../../games/pyramid.eats"
video: null
---

# Relaxed Pyramid

> **One-line summary:** Forgiving Pyramid variant — win as soon as all 28 Pyramid cards are cleared (cards may remain in Stock or Waste), with unlimited Draw-1 redeals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `relaxed_pyramid` |
| **Family** | [Pyramid Family](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `documented` · `implemented` |
| **Eatscript Source** | [games/pyramid.eats](../../../games/pyramid.eats#L251) |
| **Play Online** | [Play Relaxed Pyramid](https://solitaireengine.org/?game=relaxed_pyramid) |

---

## 1. History & Lineage

- **Origin:** A computer-era accessibility variant of [Pyramid](./pyramid.md) standard across modern solitaire suites `[GoodsolPGS]`, `[PySolFC]`, `[SolitaireForever2]`, dropping the strict requirement to also clear the Stock/Waste and allowing unlimited passes.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck.
- **Pyramid:** 28 face-up cards in a 7-row overlapping triangle (`zones 3..30`).
- **Stock:** Remaining 24 cards face-down (`zone 0`).

### Play Mechanics
- Remove any two uncovered cards (Pyramid, Waste top, or Stock top) whose ranks sum to **13**. **Kings** (`13`) clear alone to the Foundation (`zone 2`).
- **Stock / Redeals:** Turn 1 card at a time from Stock to Waste (`stock_deal_mode: "waste_draw_1"`). **Unlimited redeals** (`max_redeals: -1`).

### Win & Loss Conditions
- **Victory:** Clear all 28 cards from the Pyramid. Leftover cards in Stock or Waste do not prevent victory.
- **Loss:** No valid 13-pairs remain anywhere across the Pyramid and Stock/Waste cycle.

---

## 3. Eatscript Implementation Mapping

Defined in [games/pyramid.eats](../../../games/pyramid.eats#L251) (`layout: "pyramid"`, `tableaus: 28`, `foundations: 1`, `max_redeals: -1`).

| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 24 cards; unlimited redeals via `rpyr_stock` |
| `1` | Waste | Top card playable |
| `2` | Foundation | Cleared Kings and 13-pairs |
| `3..30` | Pyramid | 28 overlapping face-up cards |

- **Callbacks:** `pyramid_deal`, `pyramid_pick`, `pyramid_drop`, `pyramid_can_target`, `pyramid_on_target`, `pyramid_click`, `rpyr_stock`, `pyr_status`, `pyramid_eval`.

---

## 4. Solver Considerations

- Unlimited redeals make Relaxed Pyramid far more winnable than strict 2-redeal Pyramid; the solver tracks waste-cycling states to avoid infinite loops.
- **Seed Status:** `verified` (seed `1` replay-verified via `solcli.exe`).

---

## 5. References

- `[GoodsolPGS]`, `[PySolFC]`, `[SolitaireForever2]` — See [REFERENCES.md](../REFERENCES.md).
