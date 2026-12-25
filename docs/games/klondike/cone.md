---
id: "cone"
name: "Cone"
aka: []
family: "Klondike"
ancestor: "gypsy"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/klondike.eats"
video: null
---

# Cone

> **One-line summary:** Two-deck Gypsy cousin dealing 16 open cards in a cone (1-2-3-4-3-2-1), 7-card Stock row deals (requiring non-empty columns), and 4 Reserve slots for the final 4 Stock cards.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `cone` |
| **Family** | [Klondike](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/klondike.eats](../../../games/klondike.eats) |
| **Play Online** | [Play Cone](https://solitaireengine.org/?game=cone) |

---

## 1. History & Lineage

*Cone* reshapes *Gypsy* into a 7-column open cone (`1-2-3-4-3-2-1`) and gives the final 4 cards of the 88-card Stock their own four Reserve slots `[PySolFC]`, `[SolSuite]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Tableau (`10..16`):** 7 open columns dealt `[1, 2, 3, 4, 3, 2, 1]` (16 cards); build down in alternating colors moving ordered sequences together; any card fills empty columns.
- **Foundations (`2..9`):** 8 empty piles; build up in suit from Ace to King.
- **Stock (`0`) & Final-Deal Reserves (`17..20`):** 88 cards in Stock; deals 1 card to each of the 7 tableau columns (none may be empty) across 12 deals (84 cards), then deals the final 4 cards face-up into the 4 Reserve slots (`17..20`).

---

## 3. Eatscript Implementation Mapping

Defined in [games/klondike.eats](../../../games/klondike.eats): `cone_eval`, `cone_pick`, `cone_drop`, `cone_stock`, `cone_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 15` replay-verified via `solcli`).

---

## 5. References

- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).
