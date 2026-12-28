---
id: "big_spider"
name: "Big Spider"
aka: []
family: "Spider"
ancestor: "spider_4_suits"
decks: 3
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/spider.eats"
---

# Big Spider

> **One-line summary:** Three-deck Spider (156 cards) dealt into 13 symmetric columns of 6 cards with 6 clean 13-card stock deals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `big_spider` |
| **Family** | [Spider](./README.md) |
| **Decks** | 3 (156 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/spider.eats](../../../games/spider.eats) |
| **Play Online** | [Play Big Spider](https://solitaireengine.org/?game=big_spider) |

---

## 1. History & Lineage

- **Lineage:** Three-deck expansion of [Spider (4 Suits)](./spider.md), closely related to Boris Sandberg's [Spiderwort](./spiderwort.md) (`[6×6, 5×7] = 71` dealt, `85` Stock) but using a symmetric `13 × 6 = 78` deal with 6 exact 13-card stock deals `[PySolFC]`, `[WolterSolitaire]`, `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 3 standard 52-card decks (156 cards).
- **Tableau:** 13 columns of 6 cards each (78 cards); only the top card of each column starts face-up.
- **Stock:** Remaining 78 cards face-down (6 exact deals of 13 cards).
- **Foundations:** 12 empty slots for completed 13-card King-to-Ace same-suit runs.

### Play Mechanics
- **Tableau Building:** Build down by rank regardless of suit; only **same-suit** descending sequences move together as a unit. Any card or valid same-suit run may fill an empty column.
- **Stock Deals:** Clicking Stock deals 1 face-up card onto each of the 13 tableau columns. All 13 columns must be non-empty before dealing. No redeals.
- **Foundations:** Completed 13-card King-to-Ace same-suit runs automatically sweep to an empty Foundation slot (`+100` score).

### Win & Loss Conditions
- **Victory:** All 12 complete King-to-Ace same-suit runs are swept to Foundations.
- **Loss / Deadlock:** No legal moves remain.

### Rule Ambiguities & SolEngine Conventions
| Rule Point | Historical / Regional Variations | SolEngine Convention |
| :--- | :--- | :--- |
| **Initial deal** | `13 × 6` (78 dealt, Big Spider) vs. `6×6 + 7×5` (71 dealt, Spiderwort) | `13 × 6` (78 dealt, 78 Stock = 6×13) `[PySolFC]`, `[GoodsolPGS]` |
| **Empty columns on Stock deal** | Forbidden | All 13 columns must be non-empty |

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 78 cards; 6 deals of 13 |
| `1` | Waste | Unused |
| `2..13` | Foundations | 12 slots for completed K→A same-suit runs |
| `14..26` | Tableau | 13 columns of 6 cards (`[6×13]`), top face-up |

### Callbacks & Shared Helpers
- Reuses `sw_eval`, `sw_can_pick`, `sw_can_drop`, `sw_on_stock`, `sw_on_turn_end`, `sw_status` from [games/spider.eats](../../../games/spider.eats) (identical zone layout to `spiderwort`).

---

## 4. Solver Considerations

- **Search Complexity:** 156 cards across 13 columns with 12 completed runs creates a very deep search tree (`156+` ply). Standard heuristic search focuses on uncovering the 65 face-down cards and keeping same-suit runs intact before dealing each stock row.

---

## 5. References

- `[PySolFC]` — *Big Spider* rules (`pysolfc.sourceforge.io/doc/rules/bigspider.html`).
- `[WolterSolitaire]` — Politaire *Big Spider* listing (`politaire.com/help/bigspider`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).
