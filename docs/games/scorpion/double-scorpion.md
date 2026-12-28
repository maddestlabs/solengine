---
id: "double_scorpion"
name: "Double Scorpion"
aka: []
family: "Scorpion"
ancestor: "scorpion"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/scorpion.eats"
---

# Double Scorpion

> **One-line summary:** Two-deck Scorpion across 10 columns of 10 cards (first 5 columns have 4 face-down) plus a 4-card reserve Stock.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `double_scorpion` |
| **Family** | [Scorpion](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/scorpion.eats](../../../games/scorpion.eats) |
| **Play Online** | [Play Double Scorpion](https://solitaireengine.org/?game=double_scorpion) |

---

## 1. History & Lineage

- **Lineage:** Direct two-deck expansion of [Scorpion](./scorpion.md), documented in `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 2 standard 52-card decks (104 cards).
- **Tableau:** 10 columns of 10 cards each (100 dealt). The first 5 columns each have 4 face-down cards beneath 6 face-up cards (20 hidden total); the last 5 columns are all 10 cards face-up.
- **Stock:** Remaining 4 cards face-down.
- **Foundations:** 8 empty slots for completed 13-card King-to-Ace same-suit runs.

### Play Mechanics
- **Tableau Building:** Build down in **same suit**. Any face-up card may be picked up along with every card resting on top of it. Only a **King** (or stack headed by a King) may fill an empty column.
- **Stock:** Clicking Stock deals the 4 reserve cards face-up onto the first 4 tableau columns.
- **Foundations:** Completed 13-card King-to-Ace same-suit runs automatically sweep to an empty Foundation slot (`+100` score).

### Win & Loss Conditions
- **Victory:** All 8 complete King-to-Ace same-suit runs are swept to Foundations.
- **Loss / Deadlock:** No legal moves remain.

### Rule Ambiguities & SolEngine Conventions
| Rule Point | Historical / Regional Variations | SolEngine Convention |
| :--- | :--- | :--- |
| **Reserve Stock** | `10×10` + 4-card Stock (`[PySolFC]`) vs. all 104 dealt into 10 columns with no Stock | `10×10` + 4-card Stock (`[PySolFC]`) |

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 4 reserve cards; deals 1 to each of zones `10..13` |
| `1` | Waste | Unused |
| `2..9` | Foundations | 8 slots for completed K→A same-suit runs |
| `10..19` | Tableau | 10 columns of 10 (`10..14` have 4 face-down; `15..19` all face-up) |

### Callbacks & Shared Helpers
- `dscorp_deal`, `dscorp_eval`, `dscorp_pick`, `dscorp_drop`, `dscorp_stock`, `dscorp_te`, and `dscorp_status` delegating to `mscorp_*` in [games/scorpion.eats](../../../games/scorpion.eats).

---

## 4. Solver Considerations

- **Search Complexity:** Two decks of same-suit free-stack building across 10 columns with 20 hidden cards creates a deep branching search space; creating empty columns for the 8 Kings is the primary bottleneck.

---

## 5. References

- `[PySolFC]` — *Double Scorpion* rules (`pysolfc.sourceforge.io/doc/rules/doublescorpion.html`).
- `[GoodsolPGS]` — *Double Scorpion* rules (`goodsol.com/games/doublescorpion.html`).
- `[WolterSolitaire]` — Politaire *Double Scorpion* listing (`politaire.com/help/doublescorpion`).
