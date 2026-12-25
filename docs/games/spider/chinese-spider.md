---
id: "chinese_spider"
name: "Chinese Spider"
aka: []
family: "Spider"
ancestor: "spider_4_suits"
decks: 4
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/spider.eats"
---

# Chinese Spider

> **One-line summary:** Three-suit, 156-card Spider (four copies each of Spades, Hearts, and Diamonds — Clubs removed) across 12 columns of 6 cards.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `chinese_spider` |
| **Family** | [Spider](./README.md) |
| **Decks** | 4 decks, 3 suits (156 cards — Clubs omitted) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/spider.eats](../../../games/spider.eats) |
| **Play Online** | [Play Chinese Spider](https://solitaireengine.org/?game=chinese_spider) |

---

## 1. History & Lineage

- **Lineage:** Three-suit 156-card variant of [Spider (4 Suits)](./spider.md) featured in `[GoodsolPGS]`, `[WolterSolitaire]`, and `[PySolFC]`. Removing one suit from four decks produces 12 complete suit sets (4 Spades, 4 Hearts, 4 Diamonds), matching the 156-card scale of [Big Spider](./big-spider.md) while easing suit-matching pressure from 4 suits to 3.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 4 decks with all Clubs removed — 4 copies each of Spades, Hearts, and Diamonds (`4 × 3 × 13 = 156` cards).
- **Tableau:** 12 columns of 6 cards each (72 cards); only the top card of each column starts face-up.
- **Stock:** Remaining 84 cards face-down (7 exact deals of 12 cards).
- **Foundations:** 12 empty slots for completed 13-card King-to-Ace same-suit runs.

### Play Mechanics
- **Tableau Building:** Build down by rank regardless of suit; only **same-suit** descending sequences move together as a unit. Any card or valid same-suit run may fill an empty column.
- **Stock Deals:** Clicking Stock deals 1 face-up card onto each of the 12 tableau columns. All 12 columns must be non-empty before dealing. No redeals.
- **Foundations:** Completed 13-card King-to-Ace same-suit runs automatically sweep to an empty Foundation slot (`+100` score).

### Win & Loss Conditions
- **Victory:** All 12 complete King-to-Ace same-suit runs are swept to Foundations.
- **Loss / Deadlock:** No legal moves remain.

### Rule Ambiguities & SolEngine Conventions
| Rule Point | Historical / Regional Variations | SolEngine Convention |
| :--- | :--- | :--- |
| **Tableau columns** | 12 columns × 6 (72 dealt, 84 Stock = 7×12 in `[GoodsolPGS]` / `[WolterSolitaire]`) vs. 13 columns × 6 (`[PySolFC]`) | 12 columns × 6 (`[GoodsolPGS]`, `[WolterSolitaire]`) |
| **Omitted suit** | Clubs removed (Spades, Hearts, Diamonds kept) | `decks: 4, suit_count: 3` (Spades, Hearts, Diamonds) |

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 84 cards; 7 deals of 12 |
| `1` | Waste | Unused |
| `2..13` | Foundations | 12 slots for completed K→A same-suit runs |
| `14..25` | Tableau | 12 columns of 6 cards (`[6×12]`), top face-up |

### Callbacks & Shared Helpers
- `chsp_eval`, `chsp_pick`, `chsp_drop`, `chsp_stock`, `chsp_te`, `chsp_status` delegate to the shared `spider_*` helpers in [games/spider.eats](../../../games/spider.eats) over Foundations `2..13` and Tableaus `14..25`.

---

## 4. Solver Considerations

- **Search Complexity:** 156 cards across 12 columns with 3 suits makes suit-matching significantly more forgiving than 4-suit 3-deck Spider (`big_spider` / `spiderwort`), though the 156-card depth still demands high move budgets.

---

## 5. References

- `[GoodsolPGS]` — *Chinese Spider* rules (`goodsol.com/games/chinesespider.html`).
- `[WolterSolitaire]` — Politaire *Chinese Spider* listing (`politaire.com/help/chinesespider`).
- `[PySolFC]` — *Chinese Spider* rules (`pysolfc.sourceforge.io/doc/rules/chinesespider.html`).
