---
id: "lafayette"
name: "Lafayette"
aka: []
family: "Canfield"
ancestor: "canfield"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/canfield.eats"
---

# Lafayette

> **One-line summary:** Single-deck dual-foundation Canfield with 4 Aces building up and 4 Kings building down in suit (meeting anywhere), a 13-card Reserve, and Sevens filling empty spaces once Reserve clears.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `lafayette` |
| **Family** | [Canfield](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/canfield.eats](../../../games/canfield.eats) |
| **Play Online** | [Play Lafayette](https://solitaireengine.org/?game=lafayette) |

---

## 1. History & Lineage

- **Lineage:** Dual-foundation meeting-in-the-middle variant of [Canfield](./canfield.md), documented across `[GoodsolPGS]`, `[PySolFC]`, and `[WolterSolitaire]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 1 standard 52-card deck (52 cards).
- **Reserve:** 13 cards (top card face-up).
- **Tableau:** 4 columns of 1 face-up card each.
- **Stock:** Remaining 35 cards face-down.
- **Foundations:** 8 empty piles (4 Up from Aces, 4 Down from Kings).

### Play Mechanics
- **Foundations:** Left 4 piles build **up in suit from Aces**; right 4 piles build **down in suit from Kings**. The two piles of each suit may meet at any rank.
- **Tableau Building:** Build **down in alternating colors**; ordered alternating-color runs move together.
- **Empty Columns:** Automatically refilled from the Reserve; once the Reserve is empty, **Sevens only** (or Seven-led runs) may fill an empty column.
- **Stock & Waste:** Draw 3 cards at a time to Waste with **unlimited redeals**.

### Win & Loss Conditions
- **Victory:** All 52 cards built onto the 8 Foundations.
- **Loss / Deadlock:** No productive moves remain across the tableau and stock cycle.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 35 cards; Draw 3, unlimited redeals |
| `1` | Waste | Top card playable |
| `2..5` | Foundations Up | Build UP in suit from Aces |
| `6..9` | Foundations Down | Build DOWN in suit from Kings |
| `10` | Reserve | 13 cards; auto-refills empty tableau |
| `11..14` | Tableau | 4 columns; down alt-color; 7s to empty after Reserve |

### Callbacks & Shared Helpers
- `laf_deal`, `laf_eval`, `laf_pick`, `laf_drop`, `canfield_stock_3`, `laf_te`, and `laf_status` in [games/canfield.eats](../../../games/canfield.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (12 hidden Reserve cards + 35 Stock cards).
- **Search Profile:** Dual-direction foundations give strong flexibility once both an Ace and King of a suit are uncovered.

---

## 5. References

- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).
- `[PySolFC]` — *Lafayette* rules (`pysolfc.sourceforge.io/doc/rules/lafayette.html`).
- `[WolterSolitaire]` — Politaire *Lafayette* listing (`politaire.com/help/lafayette`).
