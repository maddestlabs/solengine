---
id: "algerian"
name: "Algerian"
aka: ["Algerian Patience"]
family: "Algerian"
ancestor: null
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/algerian.eats"
video: null
---

# Algerian

> **One-line summary:** Classic 2-deck patience (1905) with dual suit foundations, wrapping up-or-down suit tableaus, and a 6-pile reserve fed from Stock.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `algerian` |
| **Family** | Algerian |
| **Decks** | 2 (104 cards) |
| **Eatscript Source** | [games/algerian.eats](../../../games/algerian.eats) |

## Formal Rules

<GameLayoutDiagram />
First recorded by "Tarbart" in 1905 `[Parlett1979]`, `[BVSSolitaire]`, **Algerian** (also *Algerian Patience*) uses 2 decks. Four foundations (`0..3`) build one Ace of each suit up to King; four (`4..7`) build one King of each suit down to Ace. Eight tableau piles (`8..15`) build **up or down in suit** (wrapping K ↔ A, single cards only; any card fills an empty space). Six reserve piles (`16..21`) start with 4 face-up cards each (24 total; top cards play to foundations or tableau). Stock (`22`, 80 cards) deals **2 cards to each reserve** (6 deals = 72 cards), then deals the **final 8 cards 1 to each tableau pile** (0 redeals).

### Rule Ambiguities & SolEngine Conventions
| Rule Point | Variations | SolEngine Convention |
| :--- | :--- | :--- |
| Initial tableau deal | Empty (24+80 = 24+6×12+8) vs. 4×2+4×1 (36+68 = 36+5×12+8) | Empty tableau (6×4 reserves + 80 stock = 6×12 + 8) |

## Solver Considerations
- **Seed Status:** `verified` (verified via `solcli`).

## References
- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).
- `[BVSSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
