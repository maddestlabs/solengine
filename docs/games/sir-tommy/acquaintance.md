---
id: "acquaintance"
name: "Acquaintance"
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

# Acquaintance

> **One-line summary:** *Auld Lang Syne* with two non-shuffled redeals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `acquaintance` |
| **Family** | Sir Tommy |
| **Decks** | 1 (52 cards) |
| **Eatscript Source** | [games/sir_tommy.eats](../../../games/sir_tommy.eats) |

## Formal Rules

<GameLayoutDiagram />
A forgiving descendant of *Auld Lang Syne* `[Parlett1979]`, `[WolterSolitaire]`. All 4 Aces are pre-placed on foundations (`2..5`) and build up to King **regardless of suit**. Four cards are dealt face-up to reserve piles (`6..9`); top cards play only to foundations, with no tableau building. Clicking Stock (`0`) deals 1 card onto each reserve pile. When Stock is empty, up to **2 redeals** are allowed by gathering the reserve piles left-to-right without shuffling and turning them face-down.

## Solver Considerations
- **Seed Status:** `placeholder` (awaiting `solcli` verification).

## References
- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).
- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
