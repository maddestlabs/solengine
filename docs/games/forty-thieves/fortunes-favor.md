---
id: "fortunes_favor"
name: "Fortune's Favor"
aka: ["Fortune's Favour"]
family: "Forty Thieves"
ancestor: "busy_aces"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/forty_thieves.eats"
video: null
---

# Fortune's Favor

> **One-line summary:** Generous single-deck *Forty Thieves* variant with 4 pre-placed Aces and 12 auto-refilling tableau columns.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `fortunes_favor` |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 1 (52 cards) |
| **Eatscript Source** | [games/forty_thieves.eats](../../../games/forty_thieves.eats) |

## Formal Rules

<GameLayoutDiagram />
**Fortune's Favor** is the single-deck counterpart to *Busy Aces* `[MoreheadMottSmith1949]`, `[BVSSolitaire]`. All 4 Aces start on foundations (`2..5`), and 12 face-up cards are dealt to 12 tableau columns (`6..17`). Build down by suit (single cards only). Empty columns automatically refill from Waste (`1`), then Stock (`0`). Draw 1 from Stock to Waste, 0 redeals.

## Solver Considerations
- **Seed Status:** `placeholder` (awaiting `solcli` verification).

## References
- `[MoreheadMottSmith1949]` — See [REFERENCES.md](../REFERENCES.md).
- `[BVSSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
