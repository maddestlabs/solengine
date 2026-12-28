---
id: "scorpion_towers"
name: "Scorpion Towers"
aka: []
family: "Scorpion"
ancestor: "scorpion"
decks: 1
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/scorpion.eats"
---

# Scorpion Towers

> **One-line summary:** Thomas Warfield's open hybrid of Seahaven Towers and Scorpion: 10×5 open tableau, 4 Free Cells (2 pre-filled), and free-stack same-suit building.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `scorpion_towers` |
| **Family** | [Scorpion](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open (perfect information) |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/scorpion.eats](../../../games/scorpion.eats) |
| **Play Online** | [Play Scorpion Towers](https://solitaireengine.org/?game=scorpion_towers) |

---

## 1. History & Lineage

- **Inventor:** Created by Thomas Warfield for *Pretty Good Solitaire* `[GoodsolPGS]` and also implemented in `[PySolFC]`.
- **Lineage:** Fuses the 10×5 + 4-cell (2 pre-filled) layout of [Seahaven Towers](../freecell/seahaven-towers.md) with the in-tableau free-stack King-to-Ace pack building of [Scorpion](./scorpion.md).

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck, all 52 cards dealt **face-up**.
- **Tableau:** 10 columns of 5 cards each (50 cards).
- **Free Cells:** 4 single-card holding cells; the remaining 2 cards are dealt face-up into two of the cells, leaving 2 empty cells.
- **Foundations:** 4 empty slots for completed 13-card King-to-Ace same-suit runs.

### Play Mechanics
- **Tableau Building:** Build down in **same suit**. Any face-up tableau card may be moved together with every card resting on top of it.
- **Free Cells:** Any single exposed card may move into an empty Free Cell, and any card in a Free Cell may play back onto a matching Tableau card or legal empty column.
- **Empty Columns:** Normally only a **King** (or stack headed by a King) may fill an empty column. Once all 4 Kings are already seated at the base of tableau columns (or swept in completed runs), **any** card or stack may fill subsequent empty columns `[GoodsolPGS]`, `[PySolFC]`.
- **Foundations:** Completed 13-card King-to-Ace same-suit runs automatically sweep to an empty Foundation slot (`+100` score).

### Win & Loss Conditions
- **Victory:** All 4 complete King-to-Ace same-suit runs are swept to Foundations.
- **Loss / Deadlock:** No legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0..3` | Free Cells | 4 single-card cells (2 pre-filled on deal) |
| `4..7` | Foundations | 4 slots for completed K→A same-suit runs |
| `8..17` | Tableau | 10 open columns of 5 cards (`[5×10]`) |

### Callbacks & Shared Helpers
- `sctw_eval`, `sctw_all_kings_seated`, `sctw_pick`, `sctw_drop`, `sctw_te`, and `sch_status` in [games/scorpion.eats](../../../games/scorpion.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Open (perfect information).
- **Search Profile:** Free-stack movement combined with 4 Free Cells gives high tactical maneuverability; seating all four Kings cleanly into empty columns unlocks unrestricted column staging.

---

## 5. References

- `[GoodsolPGS]` — *Scorpion Towers* rules (`goodsol.com/games/scorpiontowers.html`).
- `[PySolFC]` — *Scorpion Towers* rules (`pysolfc.sourceforge.io/doc/rules/scorpiontowers.html`).
