---
id: "opus"
name: "Opus"
aka: []
family: "FreeCell"
ancestor: "penguin"
decks: 1
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/freecell.eats"
---

# Opus

> **One-line summary:** Tighter Penguin with only 5 Flipper cells: 3 Beak cards pre-placed on Foundations and 7 open columns of 7 building down in wrapping same suit.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `opus` |
| **Family** | [FreeCell](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open (perfect information) |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/freecell.eats](../../../games/freecell.eats) |
| **Play Online** | [Play Opus](https://solitaireengine.org/?game=opus) |

---

## 1. History & Lineage

- **Inventor:** Thomas Warfield (created for *Pretty Good Solitaire*) `[GoodsolPGS]`.
- **Lineage:** Five-cell tightening of David Parlett's [Penguin](./penguin.md) (which uses 7 Flipper cells), documented across `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck, all 52 cards dealt **face-up**.
- **Foundations:** The rank of the first card dealt (the **Beak**) sets the base rank; the other 3 matching cards are pre-placed on Foundations.
- **Tableau:** Remaining 49 cards are dealt face-up into **7 columns of 7 cards each**.
- **Flipper Cells:** **5** empty single-card temporary holding cells.

### Play Mechanics
- **Tableau Building:** Build down in **same suit**, wrapping Ace to King; ordered same-suit runs move together. Empty columns accept only the rank one below the Beak (or a run headed by that rank).
- **Flipper Cells:** Each of the 5 cells holds at most 1 single card.
- **Foundations:** Build up in suit from the Beak rank, wrapping King to Ace.

### Win & Loss Conditions
- **Victory:** All 52 cards built onto the 4 Foundations.
- **Loss / Deadlock:** No legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0..4` | Flipper Cells | 5 empty single-card cells |
| `5..8` | Foundations | 3 Beak cards pre-placed; build up in suit wrapping K→A |
| `9..15` | Tableau | 7 open columns of 7 |

### Callbacks & Shared Helpers
- `opus_on_deal`, `opus_eval`, `opus_pick`, `opus_drop`, and `opus_status` in [games/freecell.eats](../../../games/freecell.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Open (perfect information).
- **Search Profile:** Two fewer Flipper cells than Penguin turns every cell slot into a precious resource, rewarding clean same-suit run consolidation.

---

## 5. References

- `[PySolFC]` — *Opus* rules (`pysolfc.sourceforge.io/doc/rules/opus.html`).
- `[WolterSolitaire]` — Politaire *Opus* listing (`politaire.com/help/opus`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).
