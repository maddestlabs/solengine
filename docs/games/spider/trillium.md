---
id: "trillium"
name: "Trillium"
aka: []
family: "Spider"
ancestor: "spider_4_suits"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/spider.eats"
---

# Trillium

> **One-line summary:** Two-deck Spider/Yukon hybrid: 13 columns of 4 (D-U-D-U), alternating-color free-stack building, and 4 row-deals of 13.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `trillium` |
| **Family** | [Spider](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/spider.eats](../../../games/spider.eats) |
| **Play Online** | [Play Trillium](https://solitaireengine.org/?game=trillium) |

---

## 1. History & Lineage

- **Lineage:** Alternating-color free-stack two-deck Spider hybrid documented across `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`, with [Lily](./lily.md) as its Kings-only sibling.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 2 standard 52-card decks (104 cards).
- **Tableau:** 13 columns of 4 cards each (52 dealt), alternating **face-down, face-up, face-down, face-up**.
- **Stock:** Remaining 52 cards face-down (4 row-deals of 13).
- **Foundations:** 8 empty slots for completed 13-card King-to-Ace alternating-color runs.

### Play Mechanics
- **Tableau Building:** Build down in **alternating colors**; any face-up card may be moved together with every card on top of it (Yukon-style free-stack movement). Any card or stack may fill an empty column.
- **Stock:** Clicking Stock deals 1 face-up card onto each of the 13 columns (empty columns allowed). No redeals.
- **Foundations:** Completed 13-card King-to-Ace alternating-color runs automatically sweep to Foundations.

### Win & Loss Conditions
- **Victory:** All 8 complete King-to-Ace alternating-color runs swept to Foundations.
- **Loss / Deadlock:** No legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 52 cards; 4 row-deals of 13 |
| `2..9` | Foundations | 8 slots for completed K→A alternating-color runs |
| `10..22` | Tableau | 13 columns of 4 (D-U-D-U) |

### Callbacks & Shared Helpers
- `tril_deal`, `tril_eval`, `tril_pick`, `tril_drop`, `tril_stock`, `tril_te`, and `bt_status` in [games/spider.eats](../../../games/spider.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (26 interleaved hidden tableau cards + 52 hidden Stock cards).
- **Search Profile:** Alternating-color free-stack building across 13 columns gives very high solvability and fast native search.

---

## 5. References

- `[PySolFC]` — *Trillium* rules (`pysolfc.sourceforge.io/doc/rules/trillium.html`).
- `[WolterSolitaire]` — Politaire *Trillium* listing (`politaire.com/help/trillium`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).
