---
id: "swiss"
name: "Swiss"
aka:
  - "Swiss Patience"
family: "Klondike"
ancestor: "klondike_draw_1"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/klondike.eats"
---

# Swiss

> **One-line summary:** Ace-high Klondike ridge (`[1,2,3,4,5,4,3,2,1]`) with Foundations building 2 through King to Ace in suit and Aces filling empty tableau columns.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `swiss` |
| **Family** | [Klondike](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/klondike.eats](../../../games/klondike.eats) |
| **Play Online** | [Play Swiss](https://solitaireengine.org/?game=swiss) |

---

## 1. History & Lineage

- **Lineage:** Ace-high mountain-ridge variant of [Klondike](./klondike.md), documented across `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 1 standard 52-card deck (52 cards).
- **Tableau:** 9 columns dealt `[1, 2, 3, 4, 5, 4, 3, 2, 1]` (25 cards), only top cards face-up.
- **Stock:** Remaining 27 cards face-down.
- **Foundations:** 4 empty suit piles.

### Play Mechanics
- **Ace-High Ranking:** Ranks order from **2 (low) up to King, then Ace (high)**.
- **Foundations:** Start on **Twos (2)** and build up in suit `2 → 3 → ... → K → A`.
- **Tableau Building:** Build down in **alternating colors** (`A → K → Q → ... → 2`); ordered runs move together; **Aces only** fill empty columns.
- **Stock & Waste:** Draw 1 card at a time to Waste; **no redeals**.

### Win & Loss Conditions
- **Victory:** All 52 cards built onto the 4 Foundations (`2..K→A` in suit).
- **Loss / Deadlock:** Stock exhausted and no legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0..1` | Stock & Waste | 27 cards; Draw 1, 0 redeals |
| `2..5` | Foundations | 4 piles; `2..K→A` in suit |
| `6..14` | Tableau Ridge | 9 columns `[1,2,3,4,5,4,3,2,1]`, Aces empty |

### Callbacks & Shared Helpers
- `sws_val`, `sws_eval`, `sws_pick`, `sws_drop`, `wh_stock`, `sws_te`, and `klondike_status` in [games/klondike.eats](../../../games/klondike.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (16 hidden tableau cards + 27 Stock cards).
- **Search Profile:** Structurally analogous to single-pass Klondike with shifted rank order (`2=low, A=high`).

---

## 5. References

- `[PySolFC]` — *Swiss Patience* rules (`pysolfc.sourceforge.io/doc/rules/swisspatience.html`).
- `[WolterSolitaire]` — Politaire *Swiss* listing (`politaire.com/help/swiss`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).
