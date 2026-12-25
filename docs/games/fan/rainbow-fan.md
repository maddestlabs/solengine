---
id: "rainbow_fan"
name: "Rainbow Fan"
aka: []
family: "Fan"
ancestor: "the_fan"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/fan.eats"
video: null
---

# Rainbow Fan

> **One-line summary:** Two-deck bidirectional fan patience with 20 three-card fans building up or down in suit around 4 ascending (A–K) and 4 descending (K–A) Foundations, auto-refill from Stock, and 3 fan rotations.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `rainbow_fan` |
| **Family** | [Fan](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; verified seed `45`)* |
| **Eatscript Source** | [games/fan.eats](../../../games/fan.eats) |
| **Play Online** | [Play Rainbow Fan](https://solitaireengine.org/?game=rainbow_fan) |

---

## 1. History & Lineage

Renamed *Rainbow Fan* by Thomas Warfield to distinguish it from Canfield's [Rainbow](../canfield/rainbow.md), this two-deck patience pairs bidirectional same-suit fans with three top-to-bottom stack rotations `[WolterSolitaire]`, `[PySolFC]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Foundations (`2..9`):** 4 ascending (A → K in suit) and 4 descending (K → A in suit); top cards may return to tableau.
- **Tableau (`10..29`):** 20 open fans of 3 cards; build up or down in suit (single cards); empty fans auto-refill from Stock `0` (remain empty once Stock is exhausted).
- **Stock / Rotate (`0`):** 44 cards auto-refill empty fans; click to rotate the top card of each multi-card fan to its bottom (up to 3 times).

---

## 3. Eatscript Implementation Mapping

Defined in [games/fan.eats](../../../games/fan.eats): `rbf_deal`, `rbf_eval`, `rbf_pick`, `rbf_drop`, `rbf_stock`, `rbf_te`, `rbf_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 45`, replay-verified by `solcli`).

---

## 5. References

- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
