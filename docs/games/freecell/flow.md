---
id: "flow"
name: "Flow"
aka: []
family: "FreeCell"
ancestor: "bakers_game"
decks: 1
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/freecell.eats"
---

# Flow

> **One-line summary:** Open pure-skill Wave Motion variant with 8 dealt columns and 8 empty build columns, building down in suit with supermoves to assemble 4 complete K→A runs.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `flow` |
| **Family** | [FreeCell](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/freecell.eats](../../../games/freecell.eats) |
| **Play Online** | [Play Flow](https://solitaireengine.org/?game=flow) |

---

## 1. History & Lineage

- **Lineage:** Relaxed pure-skill cousin of *Wave Motion* where building is allowed on both the 8 dealt columns and the 8 empty build columns, documented across `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 1 standard 52-card deck (52 cards).
- **Dealt Columns:** 8 open columns dealt `[7, 7, 7, 7, 6, 6, 6, 6]` face-up cards (all 52 cards).
- **Build Columns:** 8 initially empty working columns.
- **Foundations:** None — complete 13-card runs are assembled directly on the columns.

### Play Mechanics
- **Building:** Build **down in same suit** across all 16 columns.
- **Supermoves:** Ordered same-suit descending runs move together up to capacity `2^(empty_other_columns)`.
- **Empty Columns:** Any single card or legal supermove sequence may fill any empty column.

### Win & Loss Conditions
- **Victory:** All 52 cards arranged into **4 complete 13-card King-to-Ace same-suit runs** (leaving 12 empty columns).
- **Loss / Deadlock:** No legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `2..9` | Dealt Columns | 8 open columns (`[7,7,7,7,6,6,6,6]`) |
| `10..17` | Build Columns | 8 empty working columns |

### Callbacks & Shared Helpers
- `flw_eval`, `flw_max_move`, `flw_pick`, `flw_drop`, and `flw_status` in [games/freecell.eats](../../../games/freecell.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Fully open (52 visible cards).
- **Search Profile:** Eight empty working columns give high supermove capacity; avoiding unnecessary splits keeps K→A suited chains intact.

---

## 5. References

- `[PySolFC]` — *Flow* rules (`pysolfc.sourceforge.io/doc/rules/flow.html`).
- `[WolterSolitaire]` — Politaire *Flow* listing (`politaire.com/help/flow`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).
