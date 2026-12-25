---
id: "triple_scorpion"
name: "Triple Scorpion"
aka: []
family: "Scorpion"
ancestor: "double_scorpion"
decks: 3
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/scorpion.eats"
---

# Triple Scorpion

> **One-line summary:** Three-deck Scorpion (156 cards) dealt into 13 columns of 12 cards (first 5 columns have 5 face-down) with no stock.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `triple_scorpion` |
| **Family** | [Scorpion](./README.md) |
| **Decks** | 3 (156 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/scorpion.eats](../../../games/scorpion.eats) |
| **Play Online** | [Play Triple Scorpion](https://solitaireengine.org/?game=triple_scorpion) |

---

## 1. History & Lineage

- **Inventor:** Thomas Warfield (created for *Pretty Good Solitaire*) `[GoodsolPGS]`.
- **Lineage:** Three-deck expansion of [Scorpion](./scorpion.md) and [Double Scorpion](./double-scorpion.md), documented in `[PySolFC]`, `[GoodsolPGS]`, and `[WolterSolitaire]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 3 standard 52-card decks (156 cards).
- **Tableau:** All 156 cards are dealt into 13 columns of 12 cards each (`13 × 12 = 156`). The first 5 columns each have 5 face-down cards beneath 7 face-up cards (25 hidden total); the remaining 8 columns are all 12 cards face-up.
- **Stock:** None.
- **Foundations:** 12 empty slots for completed 13-card King-to-Ace same-suit runs.

### Play Mechanics
- **Tableau Building:** Build down in **same suit**. Any face-up card may be picked up along with every card resting on top of it. Only a **King** (or stack headed by a King) may fill an empty column.
- **Foundations:** Completed 13-card King-to-Ace same-suit runs automatically sweep to an empty Foundation slot (`+100` score).

### Win & Loss Conditions
- **Victory:** All 12 complete King-to-Ace same-suit runs are swept to Foundations.
- **Loss / Deadlock:** No legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0..1` | Stock / Waste | Unused (all 156 cards dealt) |
| `2..13` | Foundations | 12 slots for completed K→A same-suit runs |
| `14..26` | Tableau | 13 columns of 12 (`14..18` have 5 face-down; `19..26` all face-up) |

### Callbacks & Shared Helpers
- `tscorp_deal`, `tscorp_eval`, `tscorp_pick`, `tscorp_drop`, `tscorp_te`, and `tscorp_status` delegating to `mscorp_*` in [games/scorpion.eats](../../../games/scorpion.eats).

---

## 4. Solver Considerations

- **Search Complexity:** 156 cards across 13 free-stack columns with 12 Kings-only empty-column requirements creates a marathon-scale branching search tree.

---

## 5. References

- `[PySolFC]` — *Triple Scorpion* rules (`pysolfc.sourceforge.io/doc/rules/triplescorpion.html`).
- `[GoodsolPGS]` — *Triple Scorpion* rules (`goodsol.com/games/triplescorpion.html`).
- `[WolterSolitaire]` — Politaire *Triple Scorpion* listing (`politaire.com/help/triplescorpion`).
