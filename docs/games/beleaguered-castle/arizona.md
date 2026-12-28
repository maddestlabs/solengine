---
id: "arizona"
name: "Arizona"
aka: []
family: "Beleaguered Castle"
ancestor: "phoenix"
decks: 1
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/beleaguered_castle.eats"
---

# Arizona

> **One-line summary:** Relaxed Phoenix: 6 open columns of 6 cards plus 16 open reserve cards, building down regardless of suit with movable descending runs.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `arizona` |
| **Family** | [Beleaguered Castle](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open (perfect information) |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/beleaguered_castle.eats](../../../games/beleaguered_castle.eats) |
| **Play Online** | [Play Arizona](https://solitaireengine.org/?game=arizona) |

---

## 1. History & Lineage

- **Lineage:** Any-suit relaxation of [Phoenix](./phoenix.md) (and [Stonewall](./stonewall.md)), documented across `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck, all 52 cards dealt **face-up**.
- **Tableau:** 6 open columns of 6 cards each (36 cards).
- **Reserve:** Remaining 16 cards dealt face-up into 16 single-card open reserve slots (playable at any time; cannot be refilled).
- **Foundations:** 4 empty piles built up in suit from Ace to King.

### Play Mechanics
- **Tableau Building:** Build down by rank **regardless of suit**; any descending sequence moves together as a unit; any card or valid sequence fills an empty column.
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
- `ariz_pick`, `ariz_drop` alongside `swl_eval` and `swl_status` in [games/beleaguered_castle.eats](../../../games/beleaguered_castle.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Open (perfect information).
- **Search Profile:** Any-suit descending run movement across 6 open columns with 16 open reserve cards makes Arizona highly winnable.

---

## 5. References

- `[PySolFC]` — *Arizona* rules (`pysolfc.sourceforge.io/doc/rules/arizona.html`).
- `[WolterSolitaire]` — Politaire *Arizona* listing (`politaire.com/help/arizona`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).
