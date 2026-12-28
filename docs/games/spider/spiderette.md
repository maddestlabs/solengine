---
id: "spiderette"
name: "Spiderette"
aka: ["Mini Spider"]
family: "Spider"
ancestor: "spider_4_suits"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "documented"
eatscript: "../../../games/spider.eats"
video: null
---

# Spiderette

> **One-line summary:** Compact 1-deck Spider dealt on a 7-column Klondike triangle — faster, tighter, and ruthlessly tactical.

| Field | Value |
| :--- | :--- |
| **Game ID** | `spiderette` |
| **Family** | [Spider Family](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open (21 face-down tableau cards + 24 stock cards) |
| **Status** | `documented` · `implemented` |
| **Eatscript Source** | [games/spider.eats](../../../games/spider.eats#L283-L325) |
| **Play Online** | [Play Spiderette](https://solitaireengine.org/?game=spiderette) |

---

## 1. History & Lineage

- **Origin:** A classic 20th-century single-deck condensation of 4-suit [Spider](spider.md) onto a 7-column [Klondike](../klondike/klondike.md) triangle deal `[MoreheadMottSmith1949]`, `[Parlett1979]`.
- **Design Appeal:** Cuts the table footprint and session length in half while keeping Spider's signature tension between off-suit temporary parking and pure same-suit sequence assembly.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck.
- **Tableau (7 columns):** 28 cards dealt `[1, 2, 3, 4, 5, 6, 7]` (top card of each column face-up).
- **Stock:** 24 cards remaining (3 deals of 7 cards + a final partial deal of 3 cards onto columns 1–3).
- **Foundations (4 piles):** Start empty; receive completed K→A same-suit runs.

### Play Mechanics
- Identical to [Spider](spider.md): build down in any suit, move only same-suit descending runs together, fill empty columns with any movable card/run, and require all 7 columns to be non-empty before dealing from Stock.
- Completed 13-card K→A same-suit runs automatically move to Foundations.

### Win & Loss Conditions
- **Victory:** All 4 K→A same-suit runs reach the Foundations.
- **Loss / Deadlock:** No legal moves remain.

---

## 3. Eatscript Implementation Mapping

Defined in [games/spider.eats](../../../games/spider.eats#L136-L153) and [L283-L325](../../../games/spider.eats#L283-L325).

### Zone Map
| Zone Index | Role | Count | Initial State |
| :---: | :--- | :---: | :--- |
| `0` | Stock | 1 | 24 face-down cards |
| `1..4` | Foundations | 4 | Empty |
| `5..11` | Tableau Columns | 7 | `[1,2,3,4,5,6,7]` (top card face-up) |

### Callbacks
- `sp_eval`, `sp_can_pick`, `sp_can_drop`, `sp_on_stock`, `sp_on_turn_end`, `sp_status`.

---

## 4. Solver Considerations

- With only 7 columns and 1 copy of each card (unlike 2-deck Spider where duplicate ranks offer flexibility), Spiderette is **significantly harder** than 2-suit Spider — thoughtful solvability sits around ~25–35%, and human win rates typically fall near 10–15% `[WolterSolitaire]`, `[GoodsolPGS]`.
- Clearing Column 1 early to create an empty buffer space is the single highest-value opening priority.

---

## 5. References
- `[MoreheadMottSmith1949]`, `[Parlett1979]`, `[WolterSolitaire]`, `[GoodsolPGS]`, `[PySolFC]`.
