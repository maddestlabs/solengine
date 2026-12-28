---
id: "skippy"
name: "Skippy"
aka: []
family: "FreeCell"
ancestor: "freecell"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/freecell.eats"
---

# Skippy

> **One-line summary:** Two-deck FreeCell + Canfield hybrid by Lillian Davies and Christa Baran with 8 wrapping suit Foundations, 4 Free Cells, 16 open 4-card columns, and a 39-card Stock.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `skippy` |
| **Family** | [FreeCell](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/freecell.eats](../../../games/freecell.eats) |
| **Play Online** | [Play Skippy](https://solitaireengine.org/?game=skippy) |

---

## 1. History & Lineage

- **Inventors:** Lillian Davies and Christa Baran `[WolterSolitaire]`.
- **Lineage:** Hybrid combining 4 [FreeCell](./freecell.md) storage cells with [Canfield](../canfield/canfield.md) wrapping base-rank foundations, documented across `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 2 standard 52-card decks (104 cards).
- **Foundations:** 8 piles; 1 starter card is dealt to Foundation 1 to set the wrapping **base rank**.
- **Free Cells:** 4 empty single-card holding cells.
- **Tableau:** 16 open columns of 4 face-up cards each (64 cards).
- **Stock:** Remaining 39 cards face-down.

### Play Mechanics
- **Foundations:** Build **up in suit** from the dealt base rank, **wrapping King to Ace** (13 cards each); top cards may return to play if needed.
- **Tableau Building:** Build **down regardless of suit**, moving **one card at a time**; any card fills an empty column.
- **Free Cells:** Hold at most 1 card each.
- **Stock & Waste:** Draw 1 card at a time to Waste; **no redeals**.

### Win & Loss Conditions
- **Victory:** All 104 cards built onto the 8 Foundations.
- **Loss / Deadlock:** Stock exhausted and no legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0..1` | Stock & Waste | 39 cards; Draw 1, 0 redeals |
| `2..9` | Foundations | 8 piles; wrap K→A in suit from `BASE_RANK` |
| `10..13` | Free Cells | 4 single-card cells |
| `14..29` | Tableau | 16 open columns × 4 cards |

### Callbacks & Shared Helpers
- `skp_deal`, `skp_eval`, `skp_pick`, `skp_drop`, `skp_stock`, and `skp_status` in [games/freecell.eats](../../../games/freecell.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (64 open tableau cards + 39 Stock cards).
- **Search Profile:** Sixteen short columns plus 4 Free Cells and any-suit building provide generous mobility.

---

## 5. References

- `[PySolFC]` — *Skippy* rules (`pysolfc.sourceforge.io/doc/rules/skippy.html`).
- `[WolterSolitaire]` — Politaire *Skippy* listing (`politaire.com/help/skippy`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).
