---
id: "fifty_two_card_pickup"
name: "52 Card Pickup"
aka: ["52-Card Pickup", "Fifty-Two Card Pickup", "Card Pickup"]
family: "52 Card Pickup"
ancestor: null
decks: 1
info_type: "open"
mechanic: "clearing"
status: "documented"
eatscript: "../../../games/fifty_two_card_pickup.eats"
video: null
---

# 52 Card Pickup

> **One-line summary:** The classic novelty prank digitized — all 52 cards scatter freely across the table, and you click or drag them back into one neat deck.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `fifty_two_card_pickup` |
| **Family** | 52 Card Pickup |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open |
| **Status** | `documented` · `implemented` |
| **Eatscript Source** | [games/fifty_two_card_pickup.eats](../../../games/fifty_two_card_pickup.eats#L198) |
| **Play Online** | [Play 52 Card Pickup](https://solitaireengine.org/?game=fifty_two_card_pickup) |

---

## 1. History & Lineage

- **Origin:** A traditional practical joke in which a player asks someone if they want to play "52-card pickup," throws a deck of cards into the air, and instructs them to pick it up. SolEngine preserves it as a lighthearted physics/scatter novelty mode with no losing state.

---

## 2. Formal Rules

### Setup & Deal
- **Deck:** 1 standard 52-card deck (4 suits), all cards dealt face-up across 52 individual scattered positions on the table (`layout: "scatter"`).
- **Stock:** None (`stock_deal_mode: "none"`).

### Play Mechanics
- Click any scattered card, or drag it onto the **Pickup Deck** (`zone 0`), to gather it back into the stack.
- No rank, suit, or ordering restrictions apply.

### Win & Loss Conditions
- **Victory:** All 52 cards are returned to the Pickup Deck.
- **Loss:** None — every deal is trivially winnable.

---

## 3. Eatscript Implementation Mapping

Defined in [games/fifty_two_card_pickup.eats](../../../games/fifty_two_card_pickup.eats#L198).

- **Zones:** `0` = Pickup Deck (foundation target), `1..52` = scattered single-card tableau slots.
- **Callbacks:** `p52_on_deal`, `p52_layout`, `p52_can_pick`, `p52_can_drop`, `p52_on_drop`, `p52_on_card_click`, `p52_turn_end`, `p52_on_demo_step`, `p52_status`, `p52_eval`.
- **Stats:** `PICKED UP` (cards gathered), `REMAINING` (stray cards left on the table).
- **Undo:** Enabled (`allow_undo: True`).

---

## 4. Solver Considerations

- **Seed Status:** `not_applicable` (`supports_solver: False`). Every deal is a trivial 52-click gathering loop with no deadlocks or strategic branching.
