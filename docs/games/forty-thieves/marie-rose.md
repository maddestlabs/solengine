---
id: "marie_rose"
name: "Marie Rose"
aka: []
family: "Forty Thieves"
ancestor: "sixty_thieves"
decks: 3
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/forty_thieves.eats"
video: null
---

# Marie Rose

> **One-line summary:** Three-deck Josephine / Sixty Thieves cousin with 12 open columns of 5 building down in suit with movable same-suit sequences, Draw 1, and 0 redeals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `marie_rose` |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 3 (156 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; verified seed `62`)* |
| **Eatscript Source** | [games/forty_thieves.eats](../../../games/forty_thieves.eats) |
| **Play Online** | [Play Marie Rose](https://solitaireengine.org/?game=marie_rose) |

---

## 1. History & Lineage

*Marie Rose* expands [Josephine](./josephine.md) to three decks (matching [Sixty Thieves](./sixty-thieves.md)'s 12×5 tableau while allowing same-suit sequence moves) `[WolterSolitaire]`, `[PySolFC]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Deck(s):** 3 standard 52-card decks (156 cards).
- **Foundations (`2..13`):** 12 piles building up in suit A → K.
- **Tableau (`14..25`):** 12 open columns × 5 cards (60 cards); build down in suit; same-suit descending runs move together; any card fills empty spaces.
- **Stock (`0`) & Waste (`1`):** 96 cards; Draw 1 to Waste, 0 redeals.

---

## 3. Eatscript Implementation Mapping

Defined in [games/forty_thieves.eats](../../../games/forty_thieves.eats): `mrs_eval`, `mrs_pick`, `mrs_drop`, `ft_on_stock`, `mrs_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 62`, replay-verified by `solcli`).

---

## 5. References

- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
