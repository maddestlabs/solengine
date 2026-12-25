---
id: "isabel"
name: "Isabel"
aka:
  - "Patient Pairs"
family: "Simple Pairs"
ancestor: "simple_pairs"
decks: 1
info_type: "open"
mechanic: "pairing"
status: "implemented"
eatscript: "../../../games/simple_pairs.eats"
---

# Isabel

> **One-line summary:** Open-information equal-rank pairing puzzle (also known as *Patient Pairs*): all 52 cards dealt face-up into 13 piles of 4; clear all 26 equal-rank top pairs.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `isabel` |
| **Family** | [Simple Pairs](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/simple_pairs.eats](../../../games/simple_pairs.eats) |
| **Play Online** | [Play Isabel](https://solitaireengine.org/?game=isabel) |

---

## 1. History & Lineage

- **Lineage:** Open-information 13×4 counterpart to [Simple Pairs](./simple-pairs.md) (cataloged as *Patient Pairs* in `[PySolFC]`), documented across `[WolterSolitaire]` and `[PySolFC]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 1 standard 52-card deck (52 cards).
- **Tableau:** 13 open piles of 4 cards each (all 52 cards face-up, no Stock).
- **Discard:** 1 pile for cleared pairs.

### Play Mechanics
- **Pairing:** Discard any two exposed top cards of **equal rank** (regardless of suit).
- **No Moving:** Cards cannot be shifted between piles.

### Win & Loss Conditions
- **Victory:** All 52 cards discarded in 26 equal-rank pairs.
- **Loss / Deadlock:** No matching exposed top pairs remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Discard | Cleared equal-rank pairs (win at 52) |
| `1..13` | Tableau | 13 open piles × 4 cards |

### Callbacks & Shared Helpers
- `isb_pick`, `isb_can_target`, `isb_on_target`, `isb_status`, and `wish_eval` in [games/simple_pairs.eats](../../../games/simple_pairs.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Fully open (52 visible cards).
- **Search Profile:** Crisp 26-pair search tree; resolves rapidly.

---

## 5. References

- `[WolterSolitaire]` — Politaire *Isabel* listing (`politaire.com/help/isabel`).
- `[PySolFC]` — *Patient Pairs* rules (`pysolfc.sourceforge.io/doc/rules/patientpairs.html`).
