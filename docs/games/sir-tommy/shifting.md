---
id: "shifting"
name: "Shifting"
aka: []
family: "Sir Tommy"
ancestor: "sir_tommy"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/sir_tommy.eats"
video: null
---

# Shifting

> **One-line summary:** Tactical Sir Tommy / Numerica cousin allowing single top cards to shift between the 4 tableau piles building down regardless of suit (Kings on empty piles).

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `shifting` |
| **Family** | Sir Tommy |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/sir_tommy.eats](../../../games/sir_tommy.eats) |
| **Play Online** | [Play Shifting](https://solitaireengine.org/?game=shifting) |

---

## 1. History & Lineage

*Shifting* extends *Sir Tommy* / *Numerica* by letting the player reorganize exposed cards across the four waste/tableau piles in descending rank order, turning pure parking foresight into active tableau shifting `[PySolFC]`, `[SolSuite]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 1 standard 52-card deck.
- **Stock (`0`) & Draw (`1`):** All 52 cards start in Stock; draw 1 card to Draw (must play or park before drawing again; 0 redeals).
- **Foundations (`2..5`):** 4 empty piles; build up from Ace to King **regardless of suit**.
- **Tableau Piles (`6..9`):** 4 initially empty piles.

### Play Mechanics
- **From Draw (`1`):** The drawn card may be played to a Foundation or parked onto **any** of the 4 Tableau piles regardless of rank.
- **Between Tableau Piles (`6..9`):** The top card of any Tableau pile may be shifted onto another Tableau pile **down by rank regardless of suit**, or a **King** may be shifted onto an empty Tableau pile.

---

## 3. Eatscript Implementation Mapping

Defined in [games/sir_tommy.eats](../../../games/sir_tommy.eats): `st_eval`, `st_can_pick`, `shf_can_drop`, `st_stock`, `st_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 2026` replay-verified via `solcli`).

---

## 5. References

- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).
