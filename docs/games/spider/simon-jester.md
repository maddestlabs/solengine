---
id: "simon_jester"
name: "Simon Jester"
aka: []
family: "Spider"
ancestor: "simple_simon"
decks: 2
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/spider.eats"
---

# Simon Jester

> **One-line summary:** Adam Selene's open two-deck Simple Simon: all 104 cards dealt face-up into a 14-column triangle with no stock.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `simon_jester` |
| **Family** | [Spider](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Open (perfect information) |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/spider.eats](../../../games/spider.eats) |
| **Play Online** | [Play Simon Jester](https://solitaireengine.org/?game=simon_jester) |

---

## 1. History & Lineage

- **Inventor:** Attributed to Adam Selene as a two-deck open expansion of [Simple Simon](./simple-simon.md), documented in `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.
- **Lineage:** Direct two-deck counterpart to [Simple Simon](./simple-simon.md) and sibling to [Mrs. Mop](./mrs-mop.md) (13×8 rectangular open 2-deck Spider).

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 2 standard 52-card decks (104 cards).
- **Tableau:** All 104 cards are dealt **face-up** into 14 columns in a triangular layout: `[13, 13, 12, 11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1]` (sum = 104).
- **Stock:** None.
- **Foundations:** 8 empty slots for completed 13-card King-to-Ace same-suit runs.

### Play Mechanics
- **Tableau Building:** Build down by rank regardless of suit; only **same-suit** descending sequences move together as a unit. Any card or valid same-suit run may fill an empty column.
- **Foundations:** Completed 13-card King-to-Ace same-suit runs automatically sweep to an empty Foundation slot (`+100` score).

### Win & Loss Conditions
- **Victory:** All 8 complete King-to-Ace same-suit runs are swept to Foundations.
- **Loss / Deadlock:** No productive moves remain.

### Rule Ambiguities & SolEngine Conventions
| Rule Point | Historical / Regional Variations | SolEngine Convention |
| :--- | :--- | :--- |
| **Empty column fill** | Any card/run vs. Kings only | Any card or valid same-suit sequence `[PySolFC]` |
| **Run clearing** | Automatic vs. manual drag to Foundation | Automatic sweep on turn end |

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0..1` | Stock / Waste | Unused (no Stock) |
| `2..9` | Foundations | 8 slots for completed K→A same-suit runs |
| `10..23` | Tableau | 14 open columns (`[13, 13, 12, 11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1]`) |

### Callbacks & Shared Helpers
- `sj_eval`, `sj_pick`, `sj_drop`, `sj_te`, `sj_status` delegate directly to `spider_eval`, `spider_can_pick`, `spider_can_drop`, `spider_on_turn_end`, and `spider_status` over Foundations `2..9` and Tableaus `10..23`.

---

## 4. Solver Considerations

- **Information Visibility:** Open (perfect information — all 104 cards visible from move 1).
- **Branching Factor:** High across 14 columns, though the short right-hand columns (`1, 2, 3`) provide rapid early empty columns for staging sequences.

---

## 5. References

- `[PySolFC]` — *Simon Jester* rules (`pysolfc.sourceforge.io/doc/rules/simonjester.html`).
- `[WolterSolitaire]` — Politaire *Simon Jester* listing (`politaire.com/help/simonjester`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).
