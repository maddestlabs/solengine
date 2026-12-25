---
id: ["spider_1_suit", "spider_2_suits", "spider_4_suits"]
name: "Spider (1, 2 & 4 Suits)"
aka: ["Classic Spider", "One-Suit Spider", "Two-Suit Spider", "Four-Suit Spider"]
family: "Spider"
ancestor: null
decks: 2
info_type: "half_open"
mechanic: "building"
status: "documented"
eatscript: "../../../games/spider.eats"
video: null
---

# Spider (1, 2 & 4 Suits)

> **One-line summary:** The towering two-deck pack-builder — 10 columns, 5 row-deals from the stock, and 8 King-to-Ace same-suit sequences to assemble and clear.

| Field | Value |
| :--- | :--- |
| **Game IDs** | `spider_1_suit` · `spider_2_suits` · `spider_4_suits` |
| **Family** | [Spider Family](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open (44 face-down tableau cards + 50 stock cards) |
| **Status** | `documented` · `implemented` |
| **Eatscript Source** | [games/spider.eats](../../../games/spider.eats#L157-L281) |
| **Play Online** | [1 Suit](https://solitaireengine.org/?game=spider_1_suit) · [2 Suits](https://solitaireengine.org/?game=spider_2_suits) · [4 Suits](https://solitaireengine.org/?game=spider_4_suits) |

---

## 1. History & Lineage

- **Early Print Appearance (1949):** Popularized in print by Morehead & Mott-Smith `[MoreheadMottSmith1949]`, who ranked Spider among the finest two-deck skill games ever devised; **President Franklin D. Roosevelt** was famously devoted to Spider `[MoreheadMottSmith1949]`, `[Parlett1979]`.
- **The Name:** Named for the **8 legs** of a spider — corresponding to the **8 completed 13-card foundation runs** required to win `[Parlett1979]`.
- **Digital Popularization (1998–2000):** Microsoft introduced **1-Suit** (all Spades) and **2-Suit** (Spades & Hearts) difficulty tiers in *Microsoft Plus! 98* and **Windows ME / Windows XP** *Spider Solitaire*, turning a notoriously difficult 4-suit parlor classic into one of the most played PC games in history.
- **Lineage:** Parent of the entire Spider lineage, including the 1-deck [Spiderette](spiderette.md) and the Scorpion family.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 2 decks (104 cards):
  - **1 Suit:** 8 full Spades sequences.
  - **2 Suits:** 4 Spades + 4 Hearts sequences.
  - **4 Suits:** 2 standard 52-card decks.
- **Tableau (10 columns):** 54 cards dealt `[6, 6, 6, 6, 5, 5, 5, 5, 5, 5]`; only the top card of each column starts face-up.
- **Stock:** 50 cards remaining (5 row-deals of 10 cards).
- **Foundations (8 piles):** Start empty; receive completed K→A runs.

### Play Mechanics
- **Tableau Building:** Build **down in rank regardless of suit** (e.g., `6♥` on `7♠`).
- **Moving Groups:** Only a single card or a **descending same-suit** sequence may be picked up and moved together.
- **Empty Columns:** Any movable card or valid same-suit sequence may fill an empty column.
- **Stock Deal:** Clicking the Stock deals **1 face-up card onto each of the 10 columns**. **All 10 columns must contain at least one card** before dealing from the Stock.
- **Clearing Runs:** Whenever a contiguous face-up **King-to-Ace run of the same suit** sits at the bottom of a column, it automatically moves to an empty Foundation pile.

### Win & Loss Conditions
- **Victory:** All 8 completed K→A runs reach the Foundations (104 cards cleared).
- **Loss / Deadlock:** No legal moves remain and the Stock cannot be dealt.

### Rule Ambiguities & SolEngine Conventions

| Rule Point | Historical / Regional Variations | SolEngine Convention |
| :--- | :--- | :--- |
| **Dealing with Empty Columns** | Strict classic rule forbids dealing if any column is empty `[MoreheadMottSmith1949]`, `[Parlett1979]`; some casual apps allow dealing anyway. | **Strict classic rule enforced** (`spider_on_stock` checks every column is non-empty). |
| **Clearing Completed Runs** | Manual removal vs. automatic sweep on completion. | **Automatic sweep** in `spider_on_turn_end()` (`+100` points per run). |

---

## 3. Eatscript Implementation Mapping

Defined in [games/spider.eats](../../../games/spider.eats#L114-L281).

### Zone Map
| Zone Index | Role | Count | Initial State |
| :---: | :--- | :---: | :--- |
| `0` | Stock | 1 | 50 face-down cards |
| `1..8` | Foundations | 8 | Empty |
| `9..18` | Tableau Columns | 10 | `[6,6,6,6,5,5,5,5,5,5]` (top card face-up) |

### Callbacks & Shared Helpers
- `s12_eval()` / `s4_eval()` — `spider_eval()` weighting completed runs (`+1000` / `+1500`), empty columns (`+40` / `+80`), same-suit adjacency (`+25` / `+45`), mixed-suit adjacency (`+5`), and hidden-card penalties (`-15` / `-25`).
- `s10_can_pick`, `s10_can_drop`, `s10_on_stock`, `s10_on_turn_end`, `s10_status`.

---

## 4. Solver Considerations

- **Information Visibility:** Half-Open (50 stock cards + 44 hidden tableau cards).
- **Solvability Benchmarks:**
  - **1-Suit:** Virtually 99%+ winnable with careful play `[WolterSolitaire]`.
  - **2-Suit:** ~85–95% winnable under strong search; ~50–70% for experienced humans `[WolterSolitaire]`.
  - **4-Suit:** ~80–90% thoughtful (omniscient) solvability, but only **~30–40%** under realistic hidden-information play `[WolterSolitaire]`, `[BlakeGent2019]`.
- **Strategic Core:** Creating and preserving **empty columns** is the engine of Spider — an empty column acts as a temporary free buffer to untangle mixed-suit stacks into pure same-suit runs.

---

## 5. References
- `[MoreheadMottSmith1949]`, `[Parlett1979]`, `[WolterSolitaire]`, `[BlakeGent2019]`, `[GoodsolPGS]`, `[PySolFC]`.
