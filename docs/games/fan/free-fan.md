---
id: "free_fan"
name: "Free Fan"
aka: []
family: "Fan"
ancestor: "the_fan"
decks: 1
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/fan.eats"
---

# Free Fan

> **One-line summary:** Classic 18-fan patience (The Fan) enhanced with 2 empty Free Cells for temporary single-card staging.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `free_fan` |
| **Family** | [Fan](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open (perfect information) |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/fan.eats](../../../games/fan.eats) |
| **Play Online** | [Play Free Fan](https://solitaireengine.org/?game=free_fan) |

---

## 1. History & Lineage

- **Lineage:** FreeCell-assisted variant of [The Fan](./the-fan.md) documented in `[GoodsolPGS]` and `[PySolFC]`. Adding two temporary holding cells turns the notoriously tight 18-fan layout into a high-skill open puzzle.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck, all 52 cards dealt **face-up**.
- **Tableau:** 18 fans — seventeen fans of 3 cards and one final fan of 1 card (`[3×17, 1]`).
- **Free Cells:** 2 empty single-card temporary cells.
- **Foundations:** 4 empty piles built up in suit from Ace to King.

### Play Mechanics
- **Tableau Building:** Build down in **same suit**, one card at a time. Only a **King** may fill an empty fan.
- **Free Cells:** Any single exposed card may move to an empty Free Cell and play back to a matching Foundation or Tableau fan.
- **Foundations:** Build up in suit from Ace to King.

### Win & Loss Conditions
- **Victory:** All 52 cards built onto the 4 Foundations (A→K in suit).
- **Loss / Deadlock:** No legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0..1` | Free Cells | 2 empty single-card temporary holding cells |
| `2..5` | Foundations | Build up in suit A→K |
| `6..23` | Tableau Fans | 18 open fans (`[3×17, 1]`) |

### Callbacks & Shared Helpers
- `ffan_eval`, `ffan_pick`, `ffan_drop`, and `cruel_status` in [games/fan.eats](../../../games/fan.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Open (perfect information).
- **Search Profile:** The 2 Free Cells dramatically increase solvability over classic The Fan while preserving crisp single-card same-suit tactics.

---

## 5. References

- `[GoodsolPGS]` — *Free Fan* rules (`goodsol.com/games/freefan.html`).
- `[PySolFC]` — *Free Fan* rules (`pysolfc.sourceforge.io/doc/rules/freefan.html`).
