---
id: "colorado"
name: "Colorado"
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

# Colorado

> **One-line summary:** Two-deck *Sir Tommy* builder with 20 auto-refilling reserve piles and 8 dual-direction suit foundations.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `colorado` |
| **Family** | Sir Tommy |
| **Decks** | 2 (104 cards) |
| **Eatscript Source** | [games/sir_tommy.eats](../../../games/sir_tommy.eats) |

## Formal Rules

<GameLayoutDiagram />
Closely related to *Sly Fox*, **Colorado** deals 20 face-up cards into 20 reserve piles (`10..29`) with all 8 foundations starting **empty** `[MoreheadMottSmith1949]`, `[Parlett1979]`. Four foundations (`2..5`) build one Ace of each suit up to King; four (`6..9`) build one King of each suit down to Ace. Drawn cards from Stock (`0`) may be played directly to a foundation or parked on any of the 20 reserves (no pile-to-pile moves). Unlike *Sly Fox*, empty reserve piles **auto-refill** immediately from Stock. No redeals.

## Solver Considerations
- **Seed Status:** `placeholder` (awaiting `solcli` verification).

## References
- `[MoreheadMottSmith1949]` — See [REFERENCES.md](../REFERENCES.md).
- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).
