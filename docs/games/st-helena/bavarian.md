---
id: "bavarian"
name: "Bavarian"
aka:
  - "Bavarian Patience"
family: "St. Helena"
ancestor: "german_patience"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/st_helena.eats"
---

# Bavarian

> **One-line summary:** Ten-column German Patience by Thomas Warfield: sort all 104 cards into 8 ascending 13-card wrapping sequences across 10 piles, leaving 2 spare empty columns.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `bavarian` |
| **Family** | St. Helena |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/st_helena.eats](../../../games/st_helena.eats) |
| **Play Online** | [Play Bavarian](https://solitaireengine.org/?game=bavarian) |

---

## 1. History & Lineage

- **Inventor:** Thomas Warfield (created for *Pretty Good Solitaire*) `[GoodsolPGS]`.
- **Lineage:** Ten-pile variant of [German Patience](./german-patience.md) adding 2 extra working columns, documented across `[GoodsolPGS]`, `[PySolFC]`, and `[WolterSolitaire]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 2 standard 52-card decks (104 cards).
- **Tableau / Foundations:** 10 piles, each dealt 1 face-up card (no separate Foundations).
- **Stock & Waste:** Remaining 94 cards in Stock; Draw 1 to Waste with **no redeals**.

### Play Mechanics
- **Building:** Build **up regardless of suit**, **wrapping King to Ace**, up to 13 cards per pile. Move **one top card at a time** between piles or from Waste.
- **Empty Spaces:** Any single card may fill an empty pile.

### Win & Loss Conditions
- **Victory:** Stock and Waste are empty, and all 104 cards form **8 complete 13-card ascending wrapping sequences** (leaving 2 empty piles).
- **Loss / Deadlock:** Stock exhausted and no legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0..9` | 10 Piles | Build UP wrapping K→A (any suit, max 13 cards) |
| `10` | Waste | Top card playable |
| `11` | Stock | 94 cards; Draw 1, 0 redeals |

### Callbacks & Shared Helpers
- `bav_deal`, `bav_eval`, `bav_pick`, `bav_drop`, `bav_stock`, and `bav_status` in [games/st_helena.eats](../../../games/st_helena.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (94 Stock cards).
- **Search Profile:** The 2 extra working spaces compared to *German Patience* act as free buffers for unpacking blocked sequences.

---

## 5. References

- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).
- `[PySolFC]` — *Bavarian Patience* rules (`pysolfc.sourceforge.io/doc/rules/bavarianpatience.html`).
- `[WolterSolitaire]` — Politaire *Bavarian* listing (`politaire.com/help/bavarian`).
