---
id: "incompatibility"
name: "Incompatibility"
aka: []
family: "Spider"
ancestor: "freds_spider"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/spider.eats"
---

# Incompatibility

> **One-line summary:** Two-deck Spidike / Fred's Spider variant (10×5 open tableau, direct A→K Foundations) where Stock deals skip empty columns.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `incompatibility` |
| **Family** | [Spider](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/spider.eats](../../../games/spider.eats) |
| **Play Online** | [Play Incompatibility](https://solitaireengine.org/?game=incompatibility) |

---

## 1. History & Lineage

- **Lineage:** Two-deck sibling of [Spidike](./spidike.md) and [Fred's Spider](./freds-spider.md), documented across `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 2 standard 52-card decks (104 cards).
- **Tableau:** 10 open columns of 5 cards each (50 cards face-up).
- **Stock:** Remaining 54 cards face-down.
- **Foundations:** 8 empty piles built up in suit from Ace to King.

### Play Mechanics
- **Tableau Building:** Build down by rank **regardless of suit**, moving only **same-suit** descending runs together; any card or valid run fills an empty column.
- **Stock:** Clicking Stock deals 1 face-up card onto each **non-empty** tableau column (empty columns are skipped rather than filled). No redeals.
- **Foundations:** Single exposed cards move directly to Foundations, building up in suit from Ace to King.

### Win & Loss Conditions
- **Victory:** All 104 cards built onto the 8 Foundations (A→K in suit).
- **Loss / Deadlock:** No legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 54 cards; deals 1 card onto each non-empty column |
| `2..9` | Foundations | Build up in suit A→K (single cards) |
| `10..19` | Tableau | 10 open columns of 5 (`[5×10]`) |

### Callbacks & Shared Helpers
- `inc_stock` alongside `frsp_eval`, `frsp_pick`, `frsp_drop`, `frsp_te`, and `frsp_status` in [games/spider.eats](../../../games/spider.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (50 open tableau cards + 54 hidden Stock cards).
- **Search Profile:** Skipping empty columns during Stock deals preserves valuable staging spaces, making win rates even higher than Fred's Spider.

---

## 5. References

- `[PySolFC]` — *Incompatibility* rules (`pysolfc.sourceforge.io/doc/rules/incompatibility.html`).
- `[WolterSolitaire]` — Politaire *Incompatibility* listing (`politaire.com/help/incompatibility`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).
