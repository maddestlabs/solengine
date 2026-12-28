---
id: "outback"
name: "Outback"
aka:
  - "Outback Patience"
family: "Yukon"
ancestor: "australian_patience"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/yukon.eats"
---

# Outback

> **One-line summary:** Two-deck Australian Patience by Thomas Warfield with 8 open columns of 7 cards building down in suit, Yukon free-stack moves, Kings on spaces, and a single-pass 48-card Stock.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `outback` |
| **Family** | [Yukon](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `placeholder` |
| **Eatscript Source** | [games/yukon.eats](../../../games/yukon.eats) |
| **Play Online** | [Play Outback](https://solitaireengine.org/?game=outback) |

---

## 1. History & Lineage

- **Inventor:** Thomas Warfield (created for *Pretty Good Solitaire*) `[GoodsolPGS]`.
- **Lineage:** Two-deck scaling of [Australian Patience](./australian-patience.md), documented across `[GoodsolPGS]`, `[PySolFC]`, and `[WolterSolitaire]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 2 standard 52-card decks (104 cards).
- **Tableau:** 8 open columns of 7 face-up cards each (56 cards).
- **Stock:** Remaining 48 cards face-down.
- **Foundations:** 8 empty piles built up in suit from Ace to King.

### Play Mechanics
- **Tableau Building:** Build down in **same suit**. Any face-up card (together with all cards atop it, Yukon-style) may be moved as a unit. **Kings only** (or King-led stacks) fill empty columns.
- **Stock & Waste:** Draw 1 card at a time to Waste; **no redeals**.
- **Foundations:** Build up in suit from Ace to King across 8 piles.

### Win & Loss Conditions
- **Victory:** All 104 cards built onto the 8 Foundations (A→K in suit).
- **Loss / Deadlock:** Stock exhausted and no legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 48 cards; Draw 1, 0 redeals |
| `1` | Waste | Top card playable |
| `2..9` | Foundations | 8 piles, build up in suit A→K |
| `10..17` | Tableau | 8 open columns × 7 cards |

### Callbacks & Shared Helpers
- `outb_eval`, `outb_pick`, `outb_drop`, `outb_stock`, and `outb_status` in [games/yukon.eats](../../../games/yukon.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (56 open tableau cards + 48 hidden Stock cards).
- **Search Profile:** Free-stack same-suit movement across 8 open columns makes excavating buried Aces and opening King lanes very responsive.

---

## 5. References

- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).
- `[PySolFC]` — *Outback Patience* rules (`pysolfc.sourceforge.io/doc/rules/outbackpatience.html`).
- `[WolterSolitaire]` — Politaire *Outback* listing (`politaire.com/help/outback`).
