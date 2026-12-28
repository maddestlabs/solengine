---
id: "morehead"
name: "Morehead"
aka: []
family: "Beleaguered Castle"
ancestor: "somerset"
decks: 1
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/beleaguered_castle.eats"
---

# Morehead

> **One-line summary:** Somerset building down in any suit except its own: 10 open columns (`1..7, 8, 8, 8`), single-card moves, any card fills spaces.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `morehead` |
| **Family** | [Beleaguered Castle](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open (perfect information) |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/beleaguered_castle.eats](../../../games/beleaguered_castle.eats) |
| **Play Online** | [Play Morehead](https://solitaireengine.org/?game=morehead) |

---

## 1. History & Lineage

- **Lineage:** Different-suit variant of [Somerset](../klondike/somerset.md), named in honor of solitaire historian Albert Morehead, documented across `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck, all 52 cards dealt **face-up**.
- **Tableau:** 10 open columns (`[1, 2, 3, 4, 5, 6, 7, 8, 8, 8]`).
- **Foundations:** 4 empty piles built up in suit from Ace to King.

### Play Mechanics
- **Tableau Building:** Build down by rank in **any suit except its own** (e.g., `6♠` onto `7♥`, `7♦`, or `7♣`), moving single cards only. Any single card fills an empty column.
- **Foundations:** Build up in suit from Ace to King.

### Win & Loss Conditions
- **Victory:** All 52 cards built onto the 4 Foundations (A→K in suit).
- **Loss / Deadlock:** No legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `2..5` | Foundations | Build up in suit A→K |
| `6..15` | Tableau | 10 open columns (`[1..7, 8, 8, 8]`) |

### Callbacks & Shared Helpers
- `mhd_drop` alongside `bc10_eval`, `bc10_pick`, `bc_std_status` in [games/beleaguered_castle.eats](../../../games/beleaguered_castle.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Open (perfect information).
- **Search Profile:** Allowing three suits per rank (instead of two alternating-color suits) gives Morehead noticeably broader maneuverability than Somerset.

---

## 5. References

- `[PySolFC]` — *Morehead* rules (`pysolfc.sourceforge.io/doc/rules/morehead.html`).
- `[WolterSolitaire]` — Politaire *Morehead* listing (`politaire.com/help/morehead`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).
