---
id: "kingdom"
name: "Kingdom"
aka: []
family: "Sir Tommy"
ancestor: "sir_tommy"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/sir_tommy.eats"
video: null
---

# Kingdom

> **One-line summary:** Suitless two-deck reserve patience — 8 suitless A → K foundations fed from 8 auto-refilling reserve slots and a single-pass Stock/Waste.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `kingdom` |
| **Family** | Sir Tommy |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/sir_tommy.eats](../../../games/sir_tommy.eats) |
| **Play Online** | [Play Kingdom](https://solitaireengine.org/?game=kingdom) |

---

## 1. History & Lineage

*Kingdom* strips two-deck patience down to pure suitless foundation timing across eight auto-refilling reserve slots with no tableau building `[WolterSolitaire]`, `[PySolFC]`, `[SolSuite]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Stock (`0`):** 96 cards face-down (draw 1 to Waste, 0 redeals).
- **Foundations (`2..9`):** 8 empty piles (build up A → K **regardless of suit**).
- **Reserve (`10..17`):** 8 single-card slots (no building; empty slots auto-refill from Waste/Stock).

---

## 3. Eatscript Implementation Mapping

Defined in [games/sir_tommy.eats](../../../games/sir_tommy.eats): `kng_eval`, `kng_pick`, `kng_drop`, `kng_stock`, `kng_te`, `gf_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 17` replay-verified via `solcli`).

---

## 5. References

- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
