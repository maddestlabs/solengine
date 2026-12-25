---
id: "manx"
name: "Manx"
aka: []
family: "Spider"
ancestor: "spider_1_suit"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/spider.eats"
---

# Manx

> **One-line summary:** Rick Holzgrafe's stricter Tabby Cat cousin: 4 columns building down regardless of suit (wrapping K onto A) with a 1-card Tail cell and 4-card Stock deals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `manx` |
| **Family** | [Spider](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/spider.eats](../../../games/spider.eats) |
| **Play Online** | [Play Manx](https://solitaireengine.org/?game=manx) |

---

## 1. History & Lineage

- **Inventor:** Rick Holzgrafe (*Solitaire Till Dawn*).
- **Lineage:** Tighter 1-card-Tail counterpart to *Tabby Cat*, documented across `[WolterSolitaire]` and `[PySolFC]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 1 standard 52-card deck (52 cards).
- **Tableau:** 4 columns dealt 1 face-up card each.
- **The Tail:** 1 empty single-card reserve cell.
- **Stock:** Remaining 48 cards face-down (12 deals of 4).
- **Foundations:** 4 slots for completed K→A any-suit runs.

### Play Mechanics
- **Tableau Building:** Build **down regardless of suit** (**wrapping K onto A**); ordered descending runs move together; **any** card or run fills an empty column.
- **The Tail:** Holds at most **1 single card** at a time.
- **Completed Runs:** Completed 13-card K→A sequences (any suit) automatically sweep to the Foundations.
- **Stock:** Clicking the Stock deals 1 face-up card onto each of the 4 tableau columns (no redeals).

### Win & Loss Conditions
- **Victory:** All 4 complete K→A sequences collected onto the Foundations.
- **Loss / Deadlock:** Stock exhausted and no legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 48 cards; deals 4 per click |
| `2..5` | Foundations | Completed K→A any-suit runs |
| `6..9` | Tableau | 4 columns; down any suit wrap K→A |
| `10` | The Tail | 1-card reserve cell |

### Callbacks & Shared Helpers
- `mnx_eval`, `mnx_pick`, `mnx_drop`, `mnx_stock`, `mnx_te`, and `mnx_status` in [games/spider.eats](../../../games/spider.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (48 Stock cards).
- **Search Profile:** Compact 4-column + 1-cell layout keeps search brisk.

---

## 5. References

- `[WolterSolitaire]` — Politaire *Manx* listing (`politaire.com/help/manx`).
- `[PySolFC]` — *Manx* rules (`pysolfc.sourceforge.io/doc/rules/manx.html`).
