---
id: "rainbow"
name: "Rainbow"
aka: ["Rainbow Canfield"]
family: "Canfield"
ancestor: "canfield"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "documented"
eatscript: "../../../games/canfield.eats"
video: null
---

# Rainbow

> **One-line summary:** A breezy, single-pass Canfield variant — Draw 1 with no redeals, compensated by relaxed **any-suit** tableau building.

| Field | Value |
| :--- | :--- |
| **Game ID** | `rainbow` |
| **Family** | [Canfield Family](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open (12 hidden Reserve cards + 34 Stock cards) |
| **Status** | `documented` · `implemented` |
| **Eatscript Source** | [games/canfield.eats](../../../games/canfield.eats#L236-L280) |
| **Play Online** | [Play Rainbow](https://solitaireengine.org/?game=rainbow) |

---

## 1. History & Lineage

- **Origin:** Documented in mid-20th-century compendiums as a forgiving, faster-paced variant of [Canfield](canfield.md) `[MoreheadMottSmith1949]`, `[Parlett1979]`.
- **The Tradeoff:** Removing Canfield's alternating-color restriction ("any suit" / rainbow colors) makes building cascades much easier, balanced by allowing only **one pass** through the Stock (Draw 1, 0 redeals).

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- Identical to [Canfield](canfield.md): 13-card Reserve, 1 starter card on Foundation 1 (`BASE_RANK`), 4 single-card Tableau columns, and 34 cards in Stock.

### Play Mechanics
- **Foundations:** Build **up in suit** from `BASE_RANK`, wrapping King → Ace.
- **Tableau:** Build **down in rank regardless of suit or color** (wrapping Ace → King). Whole columns move together; empty spaces auto-refill from the Reserve.
- **Stock / Waste:** Turn **1 card** at a time to the Waste. **No redeals** (1 pass only).

### Win & Loss Conditions
- **Victory:** All 52 cards reach the 4 Foundations.
- **Loss / Deadlock:** Stock is exhausted and no legal moves remain.

---

## 3. Eatscript Implementation Mapping

Defined in [games/canfield.eats](../../../games/canfield.eats#L128-L135) and [L236-L280](../../../games/canfield.eats#L236-L280), sharing the exact same zone map (`0` Stock, `1` Waste, `2..5` Foundations, `6` Reserve, `7..10` Tableaus) with `rainbow_drop_any` (`alt_color=False`) and `rainbow_stock_1` (`draw_count=1, allow_redeal=False`).

---

## 4. Solver Considerations

- Because of the single-pass Stock limit, players must avoid burying needed low-relative-rank cards in the Waste pile — every Waste card covered by another Draw-1 turn is inaccessible until the card above it is played.

---

## 5. References
- `[MoreheadMottSmith1949]`, `[Parlett1979]`, `[GoodsolPGS]`, `[PySolFC]`.
