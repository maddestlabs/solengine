---
id: "ninety_one"
name: "Ninety-One"
aka: []
family: "Ninety-One"
ancestor: null
decks: 1
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/ninety_one.eats"
video: null
---

# Ninety-One

> **One-line summary:** Open arithmetic puzzle: freely move single top cards among 13 piles of 4 until the exposed tops sum to 91.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `ninety_one` |
| **Family** | Ninety-One |
| **Decks** | 1 |
| **Eatscript Source** | [games/ninety_one.eats](../../../games/ninety_one.eats) |

## Formal Rules

<GameLayoutDiagram />
Deals all 52 cards face-up into 13 piles of 4 (`1..13`) `[MoreheadMottSmith1949]`, `[Parlett1979]`. Move single top cards freely onto any other pile until the sum of exposed top-card ranks equals **91** (`A=1..K=13`).

## Solver Considerations
- **Seed Status:** `placeholder` (awaiting `solcli` verification).

## References
- `[MoreheadMottSmith1949]` — See [REFERENCES.md](../REFERENCES.md).
- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).
