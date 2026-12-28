---
id: "saxony"
name: "Saxony"
aka: []
family: "Forty Thieves"
ancestor: "forty_thieves"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/forty_thieves.eats"
---

# Saxony

> **One-line summary:** Gentle two-deck patience with 8 pre-dealt Aces, 8 row-dealt no-build tableau piles, 4 empty Free Cells, and 4 same-suit descending Reserve piles.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `saxony` |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/forty_thieves.eats](../../../games/forty_thieves.eats) |
| **Play Online** | [Play Saxony](https://solitaireengine.org/?game=saxony) |

---

## 1. History & Lineage

- **Lineage:** Accessible two-deck patience pairing row-dealt tableau stacks with 4 Free Cells and 4 same-suit Reserve stacks, documented across `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 2 standard 52-card decks (104 cards).
- **Foundations:** All **8 Aces** are pre-dealt to the 8 Foundations.
- **Tableau:** 8 piles dealt 1 face-up card each.
- **Free Cells:** 4 empty single-card cells.
- **Reserves:** 4 empty Reserve piles.
- **Stock:** Remaining 88 cards face-down (11 row-deals of 8).

### Play Mechanics
- **Foundations:** Build **up in suit** from Ace to King across 8 piles.
- **Tableau:** No building on the 8 tableau piles; top cards play to Foundations, Free Cells, or Reserves.
- **Free Cells:** Hold at most 1 card each.
- **Reserves:** Build **down in same suit** (single cards); any card fills an empty Reserve pile.
- **Stock:** Clicking the Stock deals 1 face-up card onto each of the 8 tableau piles (no redeals).

### Win & Loss Conditions
- **Victory:** All 104 cards built onto the 8 Foundations.
- **Loss / Deadlock:** Stock exhausted and no legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 88 cards; deals 8 per click |
| `2..9` | Foundations | 8 Aces pre-dealt; build up in suit A→K |
| `10..17` | Tableau | 8 no-build row-dealt piles |
| `18..21` | Free Cells | 4 single-card holding cells |
| `22..25` | Reserves | 4 same-suit descending stacks |

### Callbacks & Shared Helpers
- `sax_deal`, `sax_eval`, `sax_pick`, `sax_drop`, `sax_stock`, and `ft_status` in [games/forty_thieves.eats](../../../games/forty_thieves.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (88 Stock cards).
- **Search Profile:** High win rate (~90%) thanks to 4 Free Cells + 4 same-suit Reserves absorbing cards between each 8-card stock wave.

---

## 5. References

- `[PySolFC]` — *Saxony* rules (`pysolfc.sourceforge.io/doc/rules/saxony.html`).
- `[WolterSolitaire]` — Politaire *Saxony* listing (`politaire.com/help/saxony`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).
