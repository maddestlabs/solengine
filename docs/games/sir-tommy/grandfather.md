---
id: "grandfather"
name: "Grandfather"
aka: []
family: "Sir Tommy"
ancestor: "colorado"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/sir_tommy.eats"
video: null
---

# Grandfather

> **One-line summary:** Two-deck Colorado / Sly Fox cousin — 20 auto-refilling tableau piles (max 2 cards each), 4 foundations UP (A→K) and 4 DOWN (K→A) in suit, 1 redeal.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `grandfather` |
| **Family** | Sir Tommy |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/sir_tommy.eats](../../../games/sir_tommy.eats) |
| **Play Online** | [Play Grandfather](https://solitaireengine.org/?game=grandfather) |

---

## 1. History & Lineage

*Grandfather* pairs twenty shallow tableau piles (capped at two cards each) with dual ascending/descending suit foundations and two passes through the stock `[WolterSolitaire]`, `[PySolFC]`, `[SolSuite]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Stock (`0`):** 84 cards face-down (draw 1 to Waste, 1 redeal / 2 passes).
- **Foundations (`2..9`):** `2..5` build **up** in suit (A → K); `6..9` build **down** in suit (K → A).
- **Tableau (`10..29`):** 20 piles × 1 card each (face-up); max 2 cards per pile from Waste; empty piles auto-refill from Waste/Stock.

---

## 3. Eatscript Implementation Mapping

Defined in [games/sir_tommy.eats](../../../games/sir_tommy.eats): `gf_deal`, `gf_eval`, `gf_pick`, `gf_drop`, `gf_stock`, `gf_te`, `gf_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 13` replay-verified via `solcli`).

---

## 5. References

- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
