---
id: "archway"
name: "Archway"
aka: []
family: "Archway"
decks: 2
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/archway.eats"
video: null
---

# Archway

> **One-line summary:** David Parlett's open two-deck patience with 4×12 tableau columns, 13 rank-sorted Arch reserve packets, and 4 single-card holding spaces.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `archway` |
| **Family** | Archway |
| **Decks** | 2 (104 cards) |
| **Eatscript Source** | [games/archway.eats](../../../games/archway.eats) |
| **Play Online** | [Play Archway](https://solitaireengine.org/?game=archway) |

## Rule Ambiguities & SolEngine Conventions

| Rule Point | Variations | SolEngine Convention |
| :--- | :--- | :--- |
| Holding spaces | Strict 0 empty cells (essentially `0%` winnable on random 4×12 deals) vs. relaxed return/holding cells | **4 single-card holding spaces** (`25..28`) matching `<1%` difficulty and skill/luck play |

## Solver Considerations
- **Seed Status:** `verified` (seed `2` verified via `solcli`).

## References
- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).
- `[GoodsolPGS]` — See [REFERENCES.md](../REFERENCES.md).
