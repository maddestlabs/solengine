---
id: "addiction"
name: "Addiction"
aka: ["Addiction Solitaire"]
family: "Gaps"
ancestor: "gaps"
decks: 1
info_type: "open"
mechanic: "sequence"
status: "implemented"
eatscript: "../../../games/gaps.eats"
video: null
---

# Addiction

> **One-line summary:** Gaps variant granting **3** partial-lock redeals instead of 2 on the classic 4×13 2-to-King suit grid.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `addiction` |
| **Family** | [Gaps](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open |
| **Status** | `implemented` |
| **Eatscript Source** | [games/gaps.eats](../../../games/gaps.eats) |
| **Play Online** | [Play Addiction](https://solitaireengine.org/?game=addiction) |

## 1. Formal Rules

<GameLayoutDiagram />
**Addiction** shares all layout, movement, and partial-lock redeal rules with [Gaps](./gaps.md) (`4×13` grid, Aces removed, Twos in column 1, `+1` same suit right of predecessor), but grants **3 redeals** instead of 2 for a higher win rate `[MoreheadMottSmith1949]`, `[BVSSolitaire]`.

## 2. Solver Considerations

- **Seed Status:** `verified` (seed `23` verified via `solcli`).

## 3. References

- `[MoreheadMottSmith1949]` — See [REFERENCES.md](../REFERENCES.md).
- `[BVSSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
