---
id: "windmill"
name: "Windmill"
aka: ["Propeller", "Dutch Mill", "Mill", "Sails"]
family: "Windmill"
ancestor: null
decks: 2
info_type: "half_open"
mechanic: "building"
status: "documented"
eatscript: "../../../games/windmill.eats"
video: null
---

# Windmill

> **One-line summary:** Classic 2-deck Victorian radial solitaire — build the central Hub Ace up to 52 cards (wrapping `K → A`) and four Corner Foundations from King down to Ace, fed by 8 auto-refilling windmill sails.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `windmill` |
| **Family** | Windmill |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `documented` · `implemented` |
| **Eatscript Source** | [games/windmill.eats](../../../games/windmill.eats#L188) |
| **Play Online** | [Play Windmill](https://solitaireengine.org/?game=windmill) |

---

## 1. History & Lineage

- **Earliest Known Print Appearance:** Recorded in Lady Adelaide Cadogan's *Illustrated Games of Patience* (c. 1870) `[Cadogan1870]` and expanded in `[Dick1883]`, `[MoreheadMottSmith1949]`, and `[Parlett1979]`. Also widely known as *Propeller*, *Dutch Mill*, *Mill*, or *Sails*.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 2 standard 52-card decks (104 cards).
- **Foundations (5):**
  - <ZoneRef z="4">Center Hub (Z4)</ZoneRef>: Starts with an **Ace**; holds up to 52 cards (`4 × 13`).
  - <ZoneRef zones="2,3,5,6">Corner Foundations (Z2, Z3, Z5, Z6)</ZoneRef>: 4 angled slots starting with **Kings**; hold 13 cards each (`K → A`).
- <ZoneRef zones="7-14">Windmill Sails (Z7–Z14)</ZoneRef>: 8 radiating open blade slots, each dealt 1 face-up card.
- <ZoneRef zones="0,1">Stock & Waste (Z0, Z1)</ZoneRef>: Remaining cards face-down (`stock_deal_mode: "waste_draw_1"`, `max_redeals: 0`).

### Play Mechanics
- **Center Hub:** Build **up regardless of suit**, **wrapping `K → A`**, up to 52 cards.
- **Corner Foundations:** Build **down regardless of suit** from `K → A`. Top cards of Corner Foundations may also be transferred onto the Center Hub (strategic "unloading" to keep the Hub advancing).
- **Windmill Sails:** No tableau building (`tableau_build: "none"`). Whenever a sail is emptied, it **automatically refills** from the Waste pile, or from the Stock if Waste is empty (`auto_refill_tableau: "waste_then_stock"`).
- **Stock / Waste:** Turn 1 card at a time to Waste; **no redeals**. Top Waste card may play directly to any Foundation.

### Win & Loss Conditions
- **Victory:** Build all 104 cards onto the 5 Foundations (52 in the Center Hub, 13 in each Corner).
- **Loss:** Stock is exhausted and no playable cards remain on the Sails or Waste.

---

## 3. Eatscript Implementation Mapping

Defined in [games/windmill.eats](../../../games/windmill.eats#L188) (`layout: "columns"`, `decks: 2`, `foundation_mode: "hub_and_corners"`, `auto_refill_tableau: "waste_then_stock"`, `wrap_ranks: True`).

- **Zones:** `0` = Stock, `1` = Waste, `2, 3, 5, 6` = Corner Foundations, `4` = Center Hub, `7..14` = 8 Windmill Sails.
- **Callbacks:** `wm_on_deal`, `wm_layout`, `wm_can_pick`, `wm_can_drop`, `wm_on_drop`, `wm_on_card_click`, `wm_on_stock_click`, `wm_status`, `wm_eval`.

---

## 4. Solver Considerations

- Supported natively with `hub_and_corners` foundation logic and `waste_then_stock` auto-refill.
- **Seed Status:** `verified` (seed `7` replay-verified via `solcli.exe`).

---

## 5. References

- `[Cadogan1870]`, `[Dick1883]`, `[MoreheadMottSmith1949]`, `[Parlett1979]`, `[GoodsolPGS]`, `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
