---
id: "freds_spider"
name: "Fred's Spider"
aka: []
family: "Spider"
ancestor: "spider_4_suits"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/spider.eats"
---

# Fred's Spider

> **One-line summary:** Fred Lunde's high-skill two-deck Spider hybrid combining an open 10×5 Spider tableau with direct Ace-to-King suit Foundations.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `freds_spider` |
| **Family** | [Spider](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open (open tableau + face-down Stock) |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/spider.eats](../../../games/spider.eats) |
| **Play Online** | [Play Fred's Spider](https://solitaireengine.org/?game=freds_spider) |

---

## 1. History & Lineage

- **Inventor:** Created by Fred Lunde and popularized via `[GoodsolPGS]`, `[PySolFC]`, and `[WolterSolitaire]`.
- **Lineage:** Hybrid descendant of [Spider (4 Suits)](./spider.md) that replaces in-tableau 13-card pack clearing with direct Klondike-style Ace-to-King suit Foundations (similar to the 1-deck hybrid [Spidike](./spidike.md)).

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 2 standard 52-card decks (104 cards).
- **Tableau:** 10 columns of 5 cards each (50 cards), **all dealt face-up**.
- **Stock:** Remaining 54 cards face-down.
- **Foundations:** 8 empty piles built up in suit from Ace to King.

### Play Mechanics
- **Foundations:** Single exposed cards move directly to Foundations, building up in suit from Ace to King.
- **Tableau:** Build down by rank regardless of suit; only **same-suit** descending sequences move together as a unit. Any card or valid same-suit run may fill an empty column.
- **Stock Deals:** Clicking Stock deals 1 face-up card onto each of the 10 tableau columns (5 full deals of 10 plus a final deal of 4 cards). All 10 columns must be non-empty before dealing from Stock. No redeals.

### Win & Loss Conditions
- **Victory:** All 104 cards are built onto the 8 Foundations (A→K in suit).
- **Loss / Deadlock:** No legal moves remain.

### Rule Ambiguities & SolEngine Conventions
| Rule Point | Historical / Regional Variations | SolEngine Convention |
| :--- | :--- | :--- |
| **Empty columns on Stock deal** | Forbidden (classic Spider) vs. allowed | All 10 columns must be non-empty `[PySolFC]` |
| **Foundations** | Direct A→K single-card building | Direct A→K in suit `[GoodsolPGS]`, `[PySolFC]` |

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 54 cards; deals 10 per click (5×10 + 4) |
| `1` | Waste | Unused |
| `2..9` | Foundations | 8 piles, build up in suit A→K |
| `10..19` | Tableau | 10 open columns of 5 cards (`[5×10]`) |

### Callbacks & Shared Helpers
- `frsp_eval`: Rewards Foundation cards (`+350`), empty columns (`+60`), same-suit adjacent descending pairs (`+30`), and off-suit pairs (`+8`).
- `frsp_pick`: Delegates to `spider_can_pick(10, 19, z, i)`.
- `frsp_drop`: Handles single-card drops onto Foundations (`2..9`) and Spider drops onto Tableau (`10..19`).
- `frsp_stock`: Delegates to `spider_on_stock(10, 19, False)`.
- `frsp_status`: Victory when total cards across `2..9` equals `104`.

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (initial 50-card tableau is completely face-up; 54-card Stock is hidden).
- **Branching & Winnability:** Direct Foundation offloading keeps the tableau lean and dramatically reduces deadlocks compared to classic 4-suit Spider, resulting in a very high win rate.

---

## 5. References

- `[GoodsolPGS]` — *Fred's Spider* rules (`goodsol.com/games/fredsspider.html`).
- `[PySolFC]` — *Fred's Spider* rules (`pysolfc.sourceforge.io/doc/rules/fredsspider.html`).
- `[WolterSolitaire]` — Politaire *Fred's Spider* listing (`politaire.com/help/fredsspider`).
