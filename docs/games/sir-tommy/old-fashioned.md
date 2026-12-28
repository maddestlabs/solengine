---
id: "old_fashioned"
name: "Old Fashioned"
aka: []
family: "Sir Tommy"
ancestor: "auld_lang_syne"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/sir_tommy.eats"
video: null
---

# Old Fashioned

> **One-line summary:** Gentler *Auld Lang Syne* / *Tam O'Shanter* cousin with shuffled Aces and 1 non-shuffled redeal.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `old_fashioned` |
| **Family** | Sir Tommy |
| **Decks** | 1 |
| **Eatscript Source** | [games/sir_tommy.eats](../../../games/sir_tommy.eats) |

## Formal Rules

<GameLayoutDiagram />
A single-deck *Sir Tommy* family variant `[Parlett1979]`. Aces remain shuffled in the deck; 4 foundations build up regardless of suit. Four reserve piles (`6..9`) receive 1 card per Stock click, with **1 non-shuffled redeal**.

## Solver Considerations
- **Seed Status:** `placeholder` (awaiting `solcli` verification).

## References
- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).
