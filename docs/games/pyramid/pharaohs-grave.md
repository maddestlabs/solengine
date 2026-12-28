---
id: "pharaohs_grave"
name: "Pharaoh's Grave"
aka: ["Pharaoh′s Grave"]
family: "Pyramid"
ancestor: null
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/pyramid.eats"
video: null
---

# Pharaoh's Grave

> **One-line summary:** Two-deck gallery/FreeCell builder whose 8 fixed-suit foundations form a 4-row pyramid (7 King-down + 1 Ace-of-Hearts-up).

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `pharaohs_grave` |
| **Family** | [Pyramid](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Eatscript Source** | [games/pyramid.eats](../../../games/pyramid.eats) |
| **Play Online** | [Play Pharaoh's Grave](https://solitaireengine.org/?game=pharaohs_grave) |

## 1. Formal Rules

<GameLayoutDiagram />
Unrelated to sum-to-13 *Pyramid*, **Pharaoh's Grave** is a two-deck gallery builder using 8 foundations arranged in a pyramid plus 8 single-card Free Cells `[BVSSolitaire]`, `[Parlett1979]`:

- **Foundations (`0..7`):** Pre-seeded with `K♥` (peak), `K♠`/`K♠` (row 2), `K♦`/`K♦` (row 3), `K♣`/`K♣` (row 4 outer) — all built **down by suit** (`K → A`) — and `A♥` (row 4 center), built **up by suit** (`A → K`).
- **Free Cells (`8..15`):** 8 holding slots accepting 1 card each from the Waste pile.
- **Stock & Waste (`17`, `16`):** 96 remaining cards dealt 1 at a time to Waste (**unlimited redeals**).

## 2. Solver Considerations

- **Seed Status:** `verified` (seed `2026` verified via `solcli`).

## 3. References

- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).
- `[BVSSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
