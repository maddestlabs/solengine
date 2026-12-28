---
id: "the_red_and_the_black"
name: "The Red and the Black"
aka: []
family: "Terrace"
ancestor: "shady_lanes"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/terrace.eats"
video: null
---

# The Red and the Black

> **One-line summary:** Two-deck alternating-color patience with 8 pre-placed Aces building UP in alternating colors, 4 tableau piles, and 4 Waste-fed Reserve Cells playing out to the Tableau.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `the_red_and_the_black` |
| **Family** | Terrace |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/terrace.eats](../../../games/terrace.eats) |
| **Play Online** | [Play The Red and the Black](https://solitaireengine.org/?game=the_red_and_the_black) |

---

## 1. History & Lineage

*The Red and the Black* is a two-deck alternating-color patience closely related to [Shady Lanes](./shady-lanes.md) (and distinct from the 8-column Forty Thieves sibling [Red and Black](../forty-thieves/red-and-black.md)) `[PySolFC]`, `[SolSuite]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Foundations (`2..9`):** All 8 Aces are pre-dealt at the start; build **UP in alternating colors** (A → K).
- **Tableau (`10..13`):** 4 piles × 1 face-up card each; build down in alternating colors (single cards; any card fills empty piles).
- **Reserve Cells (`14..17`):** 4 single-card cells starting with 1 card each; accept single cards **from the Waste only**, and play out **to the Tableau only**.
- **Stock (`0`) & Waste (`1`):** Remaining 88 cards in Stock; Draw 1 to Waste, 0 redeals.

---

## 3. Eatscript Implementation Mapping

Defined in [games/terrace.eats](../../../games/terrace.eats): `trb_deal`, `trb_eval`, `trb_pick`, `trb_drop`, `t2_stock`, `t2_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 9` replay-verified via `solcli`).

---

## 5. References

- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).
