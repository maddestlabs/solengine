---
id: "the_spark"
name: "The Spark"
aka: []
family: "Forty Thieves"
ancestor: "forty_thieves"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/forty_thieves.eats"
video: null
---

# The Spark

> **One-line summary:** Inverted two-deck Forty Thieves variant with 8 King-down foundations, 12 single-card columns building up in suit, and two Waste piles dealt 3 cards each per Stock click.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `the_spark` |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/forty_thieves.eats](../../../games/forty_thieves.eats) |
| **Play Online** | [Play The Spark](https://solitaireengine.org/?game=the_spark) |

---

## 1. History & Lineage

*The Spark* inverts the classic *Forty Thieves* building directions — building foundations **down** from Kings to Aces while building tableau piles **up** in suit — and introduces a dual-waste 3+3 stock deal `[PySolFC]`, `[SolSuite]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Stock (`0`):** 92 cards face-down (0 redeals).
- **Waste 1 (`1`) & Waste 2 (`22`):** Start empty; each Stock click deals up to 3 face-up cards to Waste 1 and up to 3 face-up cards to Waste 2.
- **Foundations (`2..9`):** 8 empty piles; start with Kings and build **down in suit** (K → A).
- **Tableau (`10..21`):** 12 columns × 1 card each (12 open cards).

### Play Mechanics
- **Tableau Building:** Build **up in the same suit** (single cards only).
- **Empty Spaces:** Any available single card (from Tableau, Waste 1, or Waste 2) may fill an empty tableau space.
- **Dual Waste:** The top card of either Waste pile is available for play to the foundations or tableau. No cards may be placed back onto a Waste pile.

---

## 3. Eatscript Implementation Mapping

Defined in [games/forty_thieves.eats](../../../games/forty_thieves.eats): `spk_eval`, `spk_pick`, `spk_drop`, `spk_stock`, `ft_status`. Zone `22` is allocated as the 13th tableau slot (`tableau_deal_counts[12] = 0`) to serve as Waste 2.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 13` replay-verified via `solcli` via specialized native solver).

---

## 5. References

- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).
