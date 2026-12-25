---
id: "selective_castle"
name: "Selective Castle"
aka: []
family: "Beleaguered Castle"
ancestor: "beleaguered_castle"
decks: 1
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/beleaguered_castle.eats"
video: null
---

# Selective Castle

> **One-line summary:** Beleaguered Castle with player-chosen foundation base rank — all 52 cards open across 8 columns, first card to a Foundation sets the wrapping base rank for all 4 suits.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `selective_castle` |
| **Family** | [Beleaguered Castle](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open |
| **Status** | `implemented` *(documented; verified seed `5`)* |
| **Eatscript Source** | [games/beleaguered_castle.eats](../../../games/beleaguered_castle.eats) |
| **Play Online** | [Play Selective Castle](https://solitaireengine.org/?game=selective_castle) |

---

## 1. History & Lineage

*Selective Castle* lets the player pick the starting foundation rank in [Streets and Alleys](./streets-and-alleys.md) / [Beleaguered Castle](./beleaguered-castle.md) with wrapping builds `[WolterSolitaire]`, `[PySolFC]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Deck(s):** 1 standard 52-card deck.
- **Foundations (`2..5`):** Start empty; first card played sets the wrapping base rank for all 4 foundations (up in suit, K → A wrap).
- **Tableau (`6..13`):** 8 open columns (`[7, 7, 7, 7, 6, 6, 6, 6]`); build down regardless of suit (wrapping); single cards; any card fills empty spaces.

---

## 3. Eatscript Implementation Mapping

Defined in [games/beleaguered_castle.eats](../../../games/beleaguered_castle.eats): `selc_eval`, `selc_pick`, `selc_drop`, `selc_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 5`, replay-verified by `solcli`).

---

## 5. References

- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
