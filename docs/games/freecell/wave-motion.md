---
id: "wave_motion"
name: "Wave Motion"
aka: []
family: "FreeCell"
ancestor: "bakers_game"
decks: 1
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/freecell.eats"
---

# Wave Motion

> **One-line summary:** David Bernazzani's pure-skill puzzle with 8 outflow-only Reserve stacks and 8 empty Build columns: build down in suit moving same-suit runs to form 4 complete K→A runs.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `wave_motion` |
| **Family** | [FreeCell](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/freecell.eats](../../../games/freecell.eats) |
| **Play Online** | [Play Wave Motion](https://solitaireengine.org/?game=wave_motion) |

---

## 1. History & Lineage

- **Inventor:** David Bernazzani (author of *Solitude for Windows*).
- **Lineage:** Parent of [Wading Pool](./wading-pool.md) and [Flow](./flow.md), documented across `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 1 standard 52-card deck (52 cards).
- **Reserve Stacks:** 8 open stacks dealt `[7, 7, 7, 7, 6, 6, 6, 6]` face-up cards (all 52 cards).
- **Build Columns:** 8 initially empty working columns.
- **Foundations:** None — complete runs are assembled directly on the Build columns.

### Play Mechanics
- **Outflow-Only Reserves:** No cards may be placed back onto the 8 Reserve stacks.
- **Build Columns:** Build **down in same suit**; ordered same-suit runs move together; any card or valid run fills an empty Build column.

### Win & Loss Conditions
- **Victory:** All 52 cards arranged into **4 complete 13-card King-to-Ace same-suit runs** on the Build columns.
- **Loss / Deadlock:** No legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `2..9` | Reserve Stacks | 8 open outflow-only stacks (`[7,7,7,7,6,6,6,6]`) |
| `10..17` | Build Columns | 8 empty working columns (down same-suit runs) |

### Callbacks & Shared Helpers
- `wm_pick`, `wm_drop` paired with `flw_eval` and `flw_status` in [games/freecell.eats](../../../games/freecell.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Fully open (52 visible cards).
- **Search Profile:** Outflow-only reserves restrict backtracking compared to *Flow*, making sequence planning decisive.

---

## 5. References

- `[PySolFC]` — *Wave Motion* rules (`pysolfc.sourceforge.io/doc/rules/wavemotion.html`).
- `[WolterSolitaire]` — Politaire *Wave Motion* listing (`politaire.com/help/wavemotion`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).
