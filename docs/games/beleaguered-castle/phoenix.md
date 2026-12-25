---
id: "phoenix"
name: "Phoenix"
aka: []
family: "Beleaguered Castle"
ancestor: "stonewall"
decks: 1
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/beleaguered_castle.eats"
---

# Phoenix

> **One-line summary:** Open Stonewall: 6 face-up columns of 6 cards plus 16 open reserve cards, building down alternating colors with movable sequences.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `phoenix` |
| **Family** | [Beleaguered Castle](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open (perfect information) |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/beleaguered_castle.eats](../../../games/beleaguered_castle.eats) |
| **Play Online** | [Play Phoenix](https://solitaireengine.org/?game=phoenix) |

---

## 1. History & Lineage

- **Lineage:** Completely open-information counterpart of [Stonewall](./stonewall.md), documented across `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck, all 52 cards dealt **face-up**.
- **Tableau:** 6 open columns of 6 cards each (36 cards).
- **Reserve:** Remaining 16 cards dealt face-up into 16 single-card open reserve slots (playable at any time; cannot be refilled).
- **Foundations:** 4 empty piles built up in suit from Ace to King.

### Play Mechanics
- **Tableau Building:** Build down in **alternating colors**; ordered runs move together as a unit; any card or valid run fills an empty column.
- **Reserve:** Any of the 16 reserve cards may play onto a Foundation or Tableau column; empty reserve slots stay empty.
- **Foundations:** Build up in suit from Ace to King.

### Win & Loss Conditions
- **Victory:** All 52 cards built onto the 4 Foundations (A→K in suit).
- **Loss / Deadlock:** No legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0..15` | Open Reserve | 16 face-up reserve cards (no drop) |
| `16..19` | Foundations | Build up in suit A→K |
| `20..25` | Tableau | 6 open columns of 6 (`[6×6]`) |

### Callbacks & Shared Helpers
- Reuses `swl_eval`, `swl_pick`, `swl_drop`, and `swl_status` in [games/beleaguered_castle.eats](../../../games/beleaguered_castle.eats) with `tableau_all_face_up: True`.

---

## 4. Solver Considerations

- **Information Visibility:** Open (perfect information).
- **Search Profile:** With all 52 cards visible and 16 reserve cards immediately accessible, Phoenix is a fast, tactical pure-skill puzzle.

---

## 5. References

- `[PySolFC]` — *Phoenix* rules (`pysolfc.sourceforge.io/doc/rules/phoenix.html`).
- `[WolterSolitaire]` — Politaire *Phoenix* listing (`politaire.com/help/phoenix`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).
