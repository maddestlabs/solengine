---
id: "florentine_patience"
name: "Florentine Patience"
aka: []
family: "Four Seasons"
ancestor: "four_seasons"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/four_seasons.eats"
video: null
---

# Florentine Patience

> **One-line summary:** *Four Seasons* variant whose center cross pile holds at most one card, balanced by one redeal.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `florentine_patience` |
| **Family** | [Four Seasons](./README.md) |
| **Decks** | 1 (52 cards) |
| **Eatscript Source** | [games/four_seasons.eats](../../../games/four_seasons.eats) |

## Formal Rules

<GameLayoutDiagram />
A classic variant of *Four Seasons* `[Parlett1979]`, `[BVSSolitaire]`. Four corner foundations (`0..3`) build up by suit from the dealt base rank (wrapping K → A), and the 4 outer cross piles (`4, 5, 7, 8`) build down regardless of suit (wrapping K on A, single cards only). The **center pile** (`6`) holds at most **one card**: nothing may be built on it, and its card may move only to a foundation or an empty outer cross pile. Draw 1 from Stock (`10`) to Waste (`9`), with **1 redeal** allowed.

## Solver Considerations
- **Seed Status:** `placeholder` (awaiting `solcli` verification).

## References
- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).
- `[BVSSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
