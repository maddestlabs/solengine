---
id: "corner_suite"
name: "Corner Suite"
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

# Corner Suite

> **One-line summary:** 3×3 empty-start grid framed by 4 Corner Foundations — play Waste cards onto empty slots or down regardless of suit; grid tops play only to the 4 Corner Foundations.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `corner_suite` |
| **Family** | Sir Tommy |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; verified seed `46`)* |
| **Eatscript Source** | [games/sir_tommy.eats](../../../games/sir_tommy.eats) |
| **Play Online** | [Play Corner Suite](https://solitaireengine.org/?game=corner_suite) |

---

## 1. History & Lineage

*Corner Suite* places four foundations at the corners of an empty 3×3 grid, combining *Sir Tommy*'s waste-fed strategy with descending rank builds `[WolterSolitaire]`, `[PySolFC]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Deck(s):** 1 standard 52-card deck.
- **4 Corner Foundations (`2..5`):** Build up in suit A → K.
- **3×3 Grid (`6..14`):** Starts completely empty; play Waste cards onto any empty slot or down 1 rank regardless of suit; cards on the grid move only to the 4 Corner Foundations.
- **Stock (`0`) & Waste (`1`):** All 52 cards start in Stock; Draw 1 to Waste, 0 redeals.

---

## 3. Eatscript Implementation Mapping

Defined in [games/sir_tommy.eats](../../../games/sir_tommy.eats): `cs_layout`, `cs_eval`, `cs_pick`, `cs_drop`, `cs_stock`, `cs_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 46`, replay-verified by `solcli`).

---

## 5. References

- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
