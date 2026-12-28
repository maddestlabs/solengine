---
id: "scorpion_ii"
name: "Scorpion II"
aka: ["Scorpion 2"]
family: "Scorpion"
ancestor: "scorpion"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/scorpion.eats"
---

# Scorpion II

> **One-line summary:** Slightly more open Scorpion where only the first 3 columns (instead of 4) begin with 3 face-down cards.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `scorpion_ii` |
| **Family** | [Scorpion](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/scorpion.eats](../../../games/scorpion.eats) |
| **Play Online** | [Play Scorpion II](https://solitaireengine.org/?game=scorpion_ii) |

---

## 1. History & Lineage

- **Lineage:** Direct single-deck relaxation of [Scorpion](./scorpion.md), reducing the initial hidden cards from 12 (four columns of 3) to 9 (three columns of 3) `[PySolFC]`, `[GoodsolPGS]`.
- **Nomenclature & Aliases:** Listed as *Scorpion II* in `[PySolFC]` and `[GoodsolPGS]`, sometimes styled *Scorpion 2*.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck.
- **Tableau:** 7 columns of 7 cards (49 dealt). The first **3** columns each start with 3 face-down cards beneath 4 face-up cards (9 hidden total); the remaining 4 columns are completely face-up.
- **Stock:** Remaining 3 cards face-down.
- **Foundations:** 4 empty slots for completed 13-card King-to-Ace same-suit runs.

### Play Mechanics
- **Tableau Building:** Build down in **same suit** (`7♠` onto `8♠`). Any face-up card may be picked up along with every card resting on top of it (Yukon-style free-stack movement). Only a **King** (or stack headed by a King) may fill an empty column.
- **Stock:** Clicking Stock deals the 3 reserve cards face-up onto the first 3 tableau columns.
- **Foundations:** Completed 13-card King-to-Ace same-suit runs automatically sweep to an empty Foundation slot (`+100` score).

### Win & Loss Conditions
- **Victory:** All 4 complete King-to-Ace same-suit runs are swept to Foundations.
- **Loss / Deadlock:** No legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 3 reserve cards; deals 1 to each of zones `6..8` |
| `1` | Waste | Unused |
| `2..5` | Foundations | 4 slots for completed K→A same-suit runs |
| `6..12` | Tableau | 7 columns of 7 (`6..8` have 3 face-down; `9..12` all face-up) |

### Callbacks & Shared Helpers
- Uses `scorp2_on_deal` alongside the shared Scorpion callbacks (`scorp_eval`, `scorp_can_pick`, `scorpion_drop`, `scorp_on_stock`, `scorp_on_turn_end`, `scorp_status`) in [games/scorpion.eats](../../../games/scorpion.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (9 hidden tableau cards + 3 hidden stock cards — 3 fewer hidden cards than classic Scorpion).
- **Winnability:** Noticeably higher than classic Scorpion because column 4 starts completely open, making early King placement and suit alignment easier.

---

## 5. References

- `[PySolFC]` — *Scorpion II* rules (`pysolfc.sourceforge.io/doc/rules/scorpionii.html`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).
