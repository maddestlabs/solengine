---
id: "dnieper"
name: "Dnieper"
aka: []
family: "Yukon"
ancestor: "kiev"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/yukon.eats"
---

# Dnieper

> **One-line summary:** Forgiving Kiev cousin where Kings wrap onto Aces on the same-suit Yukon tableau and any card or stack fills empty columns.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `dnieper` |
| **Family** | [Yukon](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/yukon.eats](../../../games/yukon.eats) |
| **Play Online** | [Play Dnieper](https://solitaireengine.org/?game=dnieper) |

---

## 1. History & Lineage

- **Lineage:** Relaxed wrapping sibling of [Kiev](./kiev.md) and [Ukrainian Solitaire](./ukrainian-solitaire.md), documented across `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 1 standard 52-card deck (52 cards).
- **Tableau:** 7 columns of 4 cards each (3 face-down + 1 face-up = 28 cards).
- **Stock:** Remaining 24 cards face-down.
- **Foundations:** 4 slots for completed K→A same-suit runs.

### Play Mechanics
- **Tableau Building:** Build down in **same suit**, **wrapping Kings onto Aces** (`A → K`). Move any face-up card together with all cards atop it (Yukon free-stack move). **Any** card or stack fills an empty column.
- **Completed Runs:** Completed 13-card K→A same-suit runs automatically sweep to the Foundations.
- **Stock:** Clicking the Stock deals 1 face-up card onto each of the 7 tableau columns (no redeals).

### Win & Loss Conditions
- **Victory:** All 4 complete King-to-Ace same-suit runs assembled and collected.
- **Loss / Deadlock:** Stock exhausted and no legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 24 cards; deals 7 per click |
| `2..5` | Foundations | Completed K→A same-suit runs |
| `6..12` | Tableau | 7×4 columns (3D + 1U) |

### Callbacks & Shared Helpers
- `dnpr_drop` paired with shared `kiev_*` callbacks in [games/yukon.eats](../../../games/yukon.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (21 hidden tableau cards + 24 Stock cards).
- **Search Profile:** Wrapping Kings onto Aces and unrestricted empty spaces make *Dnieper* noticeably more winnable than *Kiev*.

---

## 5. References

- `[PySolFC]` — *Dnieper* rules (`pysolfc.sourceforge.io/doc/rules/dnieper.html`).
- `[WolterSolitaire]` — Politaire *Dnieper* listing (`politaire.com/help/dnieper`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).
