---
id: "devils_grip"
name: "Devil's Grip"
aka: []
family: "Picture Gallery"
ancestor: "picture_gallery"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/picture_gallery.eats"
video: null
---

# Devil's Grip

> **One-line summary:** 2-deck interval-3 grid patience (Aces removed): build 2-5-8-J, 3-6-9-Q, and 4-7-10-K in suit across a 3×8 grid (draw 3, unlimited redeals).

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `devils_grip` |
| **Family** | Picture Gallery |
| **Decks** | 2 |
| **Eatscript Source** | [games/picture_gallery.eats](../../../games/picture_gallery.eats) |

## Formal Rules

<GameLayoutDiagram />
2-deck interval-3 grid patience (Aces removed): build 2-5-8-J, 3-6-9-Q, and 4-7-10-K in suit across a 3×8 grid (draw 3, unlimited redeals). `[Parlett1979]`, `[BVSSolitaire]`.

## Solver Considerations
- **Seed Status:** `verified` (verified via `solcli`).

## References
- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).
- `[BVSSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
