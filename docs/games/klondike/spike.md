---
id: "spike"
name: "Spike"
aka: []
family: "Klondike"
ancestor: "klondike_draw_1"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/klondike.eats"
---

# Spike

> **One-line summary:** Three-waste Klondike dealing 1 card from Stock onto each of 3 separate Waste piles per click (0 redeals), with all 3 Waste tops playable.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `spike` |
| **Family** | [Klondike](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/klondike.eats](../../../games/klondike.eats) |
| **Play Online** | [Play Spike](https://solitaireengine.org/?game=spike) |

---

## 1. History & Lineage

- **Lineage:** Three-waste single-pass variant of [Klondike](./klondike.md), documented across `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 1 standard 52-card deck (52 cards).
- **Tableau:** 7 columns dealt in a triangle (`[1..7]` = 28 cards), only top cards face-up.
- **Stock:** Remaining 24 cards face-down.
- **Waste:** 3 initially empty Waste piles.
- **Foundations:** 4 empty suit piles (A→K).

### Play Mechanics
- **Tableau Building:** Build down in **alternating colors**; ordered runs move together; **Kings only** fill empty columns.
- **Stock & 3 Waste Piles:** Clicking the Stock deals 1 face-up card onto each of the 3 Waste piles (0 redeals); top cards of all 3 Waste piles are playable.
- **Foundations:** Build up in suit from Ace to King.

### Win & Loss Conditions
- **Victory:** All 52 cards built onto the 4 Foundations.
- **Loss / Deadlock:** Stock exhausted and no legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 24 cards; deals 1 to each of 3 Waste piles |
| `2..5` | Foundations | Build up in suit A→K |
| `6..12` | Tableau | 1–7 triangle; Kings to empty |
| `13..15` | 3 Waste Piles | Top cards playable |

### Callbacks & Shared Helpers
- `spk_eval`, `spk_pick`, `spk_drop`, `spk_stock`, `klondike_on_turn_end`, and `klondike_status` in [games/klondike.eats](../../../games/klondike.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (21 hidden tableau cards + 24 Stock cards).
- **Search Profile:** Three concurrent Waste tops offset the single-pass Stock limit cleanly.

---

## 5. References

- `[PySolFC]` — *Spike* rules (`pysolfc.sourceforge.io/doc/rules/spike.html`).
- `[WolterSolitaire]` — Politaire *Spike* listing (`politaire.com/help/spike`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).
