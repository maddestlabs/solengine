---
id: "gotham"
name: "Gotham"
aka: []
family: "Forty Thieves"
ancestor: "new_york"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/forty_thieves.eats"
---

# Gotham

> **One-line summary:** Relaxed New York cousin by Thomas Warfield with 8 wrapping suit Foundations, any-suit tableau building with movable same-suit runs, and 3 choosable Waste piles.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `gotham` |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/forty_thieves.eats](../../../games/forty_thieves.eats) |
| **Play Online** | [Play Gotham](https://solitaireengine.org/?game=gotham) |

---

## 1. History & Lineage

- **Inventor:** Thomas Warfield (created for *Pretty Good Solitaire*) `[GoodsolPGS]`.
- **Lineage:** Relaxed variant of [New York](./new-york.md), documented across `[GoodsolPGS]`, `[PySolFC]`, and `[WolterSolitaire]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 2 standard 52-card decks (104 cards).
- **Foundations:** 8 piles; 1 starter card is dealt to Foundation 1 to set the wrapping **base rank**.
- **Tableau:** 8 piles dealt 1 face-up card each.
- **Waste:** 3 initially empty choosable Waste piles.
- **Stock:** Remaining 95 cards face-down.

### Play Mechanics
- **Foundations:** Build **up in suit** from the dealt base rank, **wrapping King to Ace** (13 cards each).
- **Tableau Building:** Build **down regardless of suit** (wrapping A→K); **ordered same-suit runs** move together; any card or valid run fills an empty column.
- **Stock & 3 Waste Piles:** Draw 1 card from Stock and place it onto any of the 3 Waste piles (no redeals); top cards of all 3 Waste piles are playable.

### Win & Loss Conditions
- **Victory:** All 104 cards built onto the 8 Foundations.
- **Loss / Deadlock:** Stock exhausted and no legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0..1` | Stock & Draw Slot | 95 cards; draw 1 to place on Waste 1–3 |
| `2..9` | Foundations | 8 piles; wrap K→A in suit from `BASE_RANK` |
| `10..17` | Tableau | 8 piles; down any suit, move same-suit runs |
| `18..20` | 3 Waste Piles | Choosable drop targets for drawn cards |

### Callbacks & Shared Helpers
- `gth_eval`, `gth_pick`, `gth_drop` paired with `ny_deal`, `ny_stock`, and `ft_status` in [games/forty_thieves.eats](../../../games/forty_thieves.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (95 Stock cards).
- **Search Profile:** Any-suit drops, movable same-suit runs, and 3 choosable Waste piles provide strong tactical control.

---

## 5. References

- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).
- `[PySolFC]` — *Gotham* rules (`pysolfc.sourceforge.io/doc/rules/gotham.html`).
- `[WolterSolitaire]` — Politaire *Gotham* listing (`politaire.com/help/gotham`).
