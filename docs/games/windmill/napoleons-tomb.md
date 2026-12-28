---
id: "napoleons_tomb"
name: "Napoleon's Tomb"
aka: ["Napoleon's Grave"]
family: "Windmill"
ancestor: null
decks: 1
info_type: "half_open"
mechanic: "building"
status: "documented"
eatscript: "../../../games/windmill.eats"
video: null
---

# Napoleon's Tomb

> **One-line summary:** Classic 1-deck Victorian radial solitaire — build the central Tomb down from 6 to Ace (wrapping `A → 6`, 24 cards) and four angled Corner Foundations up from 7 to King, aided by 4 cross helper cells.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `napoleons_tomb` |
| **Family** | Windmill |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `documented` · `implemented` |
| **Eatscript Source** | [games/windmill.eats](../../../games/windmill.eats#L385) |
| **Play Online** | [Play Napoleon's Tomb](https://solitaireengine.org/?game=napoleons_tomb) |

---

## 1. History & Lineage

- **Earliest Known Print Appearance:** Documented in *Dick's Games of Patience* (1883) `[Dick1883]` and later standard compendiums `[MoreheadMottSmith1949]`, `[Parlett1979]`. Also known as *Napoleon's Grave*.
- **Disambiguation:** Not to be confused with *St. Helena* (also called *Washington's Favorite*), a distinct two-deck solitaire.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck.
- **Foundations (5):**
  - **Center Tomb (`zone 4`):** Starts with a **6** (or built once a 6 is placed); holds 24 cards total (`4 × 6`).
  - **Corner Foundations (`zones 2, 3, 5, 6`):** 4 angled slots starting with **7s**; hold 7 cards each (`7 → K`).
- **Helper Cells (4):** 4 cross slots around the Tomb (`zones 7..10`), each dealt 1 face-up card (`tableau_deal_counts: [1, 1, 1, 1]`).
- **Stock:** Remaining cards face-down (`stock_deal_mode: "waste_draw_1"`, `max_redeals: 0`).

### Play Mechanics
- **Center Tomb:** Build **down regardless of suit** (`6 → 5 → 4 → 3 → 2 → A`), **wrapping `A → 6`** until all 24 low cards are placed.
- **Corner Foundations:** Build **up regardless of suit** from `7 → K`.
- **Helper Cells:** Each holds 1 card (`tableau_build: "none"`). Empty helper cells accept the top card of the Waste pile.
- **Stock / Waste:** Turn 1 card at a time to Waste; **no redeals**. Top Waste card may play to any Foundation or an empty Helper Cell.

### Win & Loss Conditions
- **Victory:** Build all 52 cards onto the 5 Foundations (24 in the Center Tomb, 7 in each Corner).
- **Loss:** Stock is exhausted and no playable cards remain on the Helper Cells or Waste.

---

## 3. Eatscript Implementation Mapping

Defined in [games/windmill.eats](../../../games/windmill.eats#L385) (`layout: "columns"`, `foundation_mode: "hub_down_corners_up"`, `wrap_ranks: True`).

- **Zones:** `0` = Stock, `1` = Waste, `2, 3, 5, 6` = Corner Foundations, `4` = Center Tomb, `7..10` = 4 Helper Cells.
- **Callbacks:** `nt_on_deal`, `nt_layout`, `nt_can_pick`, `nt_can_drop`, `nt_on_drop`, `nt_on_card_click`, `nt_on_stock_click`, `nt_status`, `nt_eval`.

---

## 4. Solver Considerations

- Supported by the native solver with `hub_down_corners_up` foundation mode (~65k states evaluated in ~34 ms).
- **Seed Status:** `verified` (seeds `1`, `2`, `34` replay-verified via `solcli.exe`).

---

## 5. References

- `[Dick1883]`, `[MoreheadMottSmith1949]`, `[Parlett1979]`, `[GoodsolPGS]`, `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
