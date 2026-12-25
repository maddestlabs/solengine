---
id: "fanny"
name: "Fanny"
aka: []
family: "Sir Tommy"
ancestor: "frog"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/sir_tommy.eats"
video: null
---

# Fanny

> **One-line summary:** Closed-reserve cousin of Frog — a 12-card hidden Reserve (top card visible; Aces start on Foundations), 5 waste piles, and 8 suitless rank-up foundations A to K.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `fanny` |
| **Family** | Sir Tommy |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/sir_tommy.eats](../../../games/sir_tommy.eats) |
| **Play Online** | [Play Fanny](https://solitaireengine.org/?game=fanny) |

---

## 1. History & Lineage

*Fanny* is a two-deck *Frog* (*Le Crapaud*) variant that deals a 12-card reserve face-down (only the top card exposed) alongside five waste piles and eight suitless foundations `[PySolFC]`, `[SolSuite]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Fanny Reserve (`15`):** 12 cards dealt face-down (Aces dealt here go straight to Foundations); top card flips face-up automatically.
- **Foundations (`2..9`):** 8 piles; build up A → K **regardless of suit**.
- **5 Waste Piles (`10..14`):** Park drawn cards here; top cards play only to Foundations.
- **Stock (`0`) & Draw (`1`):** Turn 1 card to Draw (must play or park before drawing again; 0 redeals).

---

## 3. Eatscript Implementation Mapping

Defined in [games/sir_tommy.eats](../../../games/sir_tommy.eats): `fanny_deal`, `ff_eval`, `ff_pick`, `ff_drop`, `st_stock`, `fanny_te`, `gf_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 23` replay-verified via `solcli`).

---

## 5. References

- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).
