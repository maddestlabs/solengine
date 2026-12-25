---
id: "carousel"
name: "Carousel"
aka: []
family: "Calculation"
ancestor: "calculation"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/calculation.eats"
video: null
---

# Carousel

> **One-line summary:** Radial 96-card (no Kings) two-deck patience — 8 Even (2–Q by 2s) and 8 Odd (3–J by 2s) suit foundations plus a central alternating-color Ace pile, fed by 8 four-card ring columns that auto-refill 4 cards at a time.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `carousel` |
| **Family** | Calculation |
| **Decks** | 2 without Kings (96 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; verified seed `41`)* |
| **Eatscript Source** | [games/calculation.eats](../../../games/calculation.eats) |
| **Play Online** | [Play Carousel](https://solitaireengine.org/?game=carousel) |

---

## 1. History & Lineage

*Carousel* omits all eight Kings to create a symmetric 96-card parity-building patience with a central Ace pile, sixteen step-by-two foundations, and eight auto-refilling ring columns `[WolterSolitaire]`, `[PySolFC]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Deck(s):** 2 decks with all Kings removed (96 cards).
- **Even Foundations (`2..9`):** 8 piles starting on Twos, building up by 2s in suit (`2-4-6-8-10-Q`).
- **Odd Foundations (`10..17`):** 8 piles starting on Threes, building up by 2s in suit (`3-5-7-9-J`).
- **Central Ace Foundation (`18`):** Collects all 8 Aces in alternating colors.
- **8 Ring Columns (`19..26`):** 4 open cards each (32 cards); build down by 1 in suit (single cards); empty columns auto-refill with up to 4 cards from Waste/Stock.
- **Stock (`0`) & Waste (`1`):** 64 cards; Draw 1 to Waste, 0 redeals.

---

## 3. Eatscript Implementation Mapping

Defined in [games/calculation.eats](../../../games/calculation.eats): `car_deal`, `car_layout`, `car_eval`, `car_pick`, `car_drop`, `car_stock`, `car_te`, `car_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 41`, replay-verified by `solcli`).

---

## 5. References

- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
