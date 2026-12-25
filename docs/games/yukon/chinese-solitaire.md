---
id: "chinese_solitaire"
name: "Chinese"
aka:
  - "Chinese Solitaire"
  - "Chinese Discipline"
family: "Yukon"
ancestor: "yukon"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/yukon.eats"
---

# Chinese

> **One-line summary:** Yukon meets Scorpion: 49 cards dealt into 7 columns of 7 (cols 1–3 open, cols 4–7 with 3–6 hidden) plus a 3-card Stock dealing onto columns 1–3, alternating-color Yukon moves, Kings on spaces.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `chinese_solitaire` |
| **Family** | [Yukon](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/yukon.eats](../../../games/yukon.eats) |
| **Play Online** | [Play Chinese](https://solitaireengine.org/?game=chinese_solitaire) |

---

## 1. History & Lineage

- **Lineage:** Hybrid combining [Yukon](./yukon.md) alternating-color free-stack movement with Scorpion's 49+3 deal structure, documented across `[PySolFC]` and `[WolterSolitaire]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 1 standard 52-card deck (52 cards).
- **Tableau:** 7 columns of 7 cards (49 cards): Columns 1–3 are dealt all face-up; Columns 4–7 have 3, 4, 5, and 6 face-down base cards respectively.
- **Stock:** Remaining 3 cards face-down.
- **Foundations:** 4 empty suit piles (A→K).

### Play Mechanics
- **Tableau Building:** Build down in **alternating colors**. Any face-up card (together with all cards atop it, Yukon-style) may be moved as a unit. **Kings only** fill empty columns.
- **Stock:** Click to deal the 3 Stock cards face-up onto Columns 1–3 (1 per column).
- **Foundations:** Build up in suit from Ace to King.

### Win & Loss Conditions
- **Victory:** All 52 cards built onto the 4 Foundations.
- **Loss / Deadlock:** No legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 3 cards; deals 1 each onto columns 1–3 |
| `2..5` | Foundations | Build up in suit A→K |
| `6..12` | Tableau | 7×7 columns (0/0/0/3/4/5/6 hidden) |

### Callbacks & Shared Helpers
- `chs_deal`, `chs_eval`, `chs_pick`, `chs_drop`, `chs_stock`, `chs_te`, and `chs_status` in [games/yukon.eats](../../../games/yukon.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (18 hidden tableau cards + 3 Stock cards).
- **Search Profile:** Native Yukon free-stack solver with `deal_first_n_columns` (3).

---

## 5. References

- `[PySolFC]` — *Chinese Solitaire* rules (`pysolfc.sourceforge.io/doc/rules/chinesesolitaire.html`).
- `[WolterSolitaire]` — Politaire *Chinese* listing (`politaire.com/help/chinese`).
