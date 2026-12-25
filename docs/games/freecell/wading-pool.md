---
id: "wading_pool"
name: "Wading Pool"
aka: []
family: "FreeCell"
ancestor: "wave_motion"
decks: 1
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/freecell.eats"
---

# Wading Pool

> **One-line summary:** Forgiving Wave Motion cousin permitting single-card same-suit builds onto the 8 Reserve stacks while ordered same-suit runs move freely across the 8 Build columns.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `wading_pool` |
| **Family** | [FreeCell](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/freecell.eats](../../../games/freecell.eats) |
| **Play Online** | [Play Wading Pool](https://solitaireengine.org/?game=wading_pool) |

---

## 1. History & Lineage

- **Lineage:** Intermediate variant between [Wave Motion](./wave-motion.md) (outflow-only reserves) and [Flow](./flow.md) (full building on reserves), documented across `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 1 standard 52-card deck (52 cards).
- **Reserve Stacks:** 8 open stacks dealt `[7, 7, 7, 7, 6, 6, 6, 6]` face-up cards (all 52 cards).
- **Build Columns:** 8 initially empty working columns.
- **Foundations:** None.

### Play Mechanics
- **Reserve Stacks:** Single cards may be built **down in same suit** or placed into empty Reserve spaces.
- **Build Columns:** Ordered **same-suit descending runs** move freely onto same-suit targets or empty Build columns.

### Win & Loss Conditions
- **Victory:** All 52 cards arranged into **4 complete 13-card King-to-Ace same-suit runs**.
- **Loss / Deadlock:** No legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `2..9` | Reserve Stacks | 8 open stacks; single-card same-suit drops allowed |
| `10..17` | Build Columns | 8 empty working columns (same-suit runs) |

### Callbacks & Shared Helpers
- `wp_drop` paired with `wm_pick`, `flw_eval`, and `flw_status` in [games/freecell.eats](../../../games/freecell.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Fully open (52 visible cards).
- **Search Profile:** Very high win rate (~95%) thanks to single-card reserve parking.

---

## 5. References

- `[PySolFC]` — *Wading Pool* rules (`pysolfc.sourceforge.io/doc/rules/wadingpool.html`).
- `[WolterSolitaire]` — Politaire *Wading Pool* listing (`politaire.com/help/wadingpool`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).
