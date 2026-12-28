---
id: "lady_betty"
name: "Lady Betty"
aka: []
family: "Sir Tommy"
ancestor: "sir_tommy"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/sir_tommy.eats"
video: null
---

# Lady Betty

> **One-line summary:** Suit-building *Sir Tommy* variant with six empty waste piles.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `lady_betty` |
| **Family** | Sir Tommy |
| **Decks** | 1 (52 cards) |
| **Eatscript Source** | [games/sir_tommy.eats](../../../games/sir_tommy.eats) |

## Formal Rules

<GameLayoutDiagram />
**Lady Betty** tightens *Sir Tommy*'s foundation rule to **suit-matched** ascending sequences (`A → K` on `2..5`) while granting **6** empty reserve/waste piles (`6..11`) instead of 4 `[Parlett1979]`, `[MoreheadMottSmith1949]`. Draw 1 card from Stock (`0`) to the Draw Slot (`1`); play it directly to a foundation or park it on any of the 6 piles (no building or transferring between piles). Top cards of the 6 piles play only to foundations. No redeals.

## Solver Considerations
- **Seed Status:** `placeholder` (awaiting `solcli` verification).

## References
- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).
- `[MoreheadMottSmith1949]` — See [REFERENCES.md](../REFERENCES.md).
