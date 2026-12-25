---
id: "scorpion_head"
name: "Scorpion Head"
aka: []
family: "Scorpion"
ancestor: "scorpion"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/scorpion.eats"
video: null
---

# Scorpion Head

> **One-line summary:** Scorpion with 4 single-card Free Cells and all 52 cards dealt across 7 columns ([8, 8, 8, 7, 7, 7, 7]), building down in suit with free-stack moves.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `scorpion_head` |
| **Family** | [Scorpion](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; verified seed `2026`)* |
| **Eatscript Source** | [games/scorpion.eats](../../../games/scorpion.eats) |
| **Play Online** | [Play Scorpion Head](https://solitaireengine.org/?game=scorpion_head) |

---

## 1. History & Lineage

*Scorpion Head* adds four empty Free Cells to [Scorpion](./scorpion.md) and deals all 52 cards directly onto the seven tableau columns `[WolterSolitaire]`, `[PySolFC]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Deck(s):** 1 standard 52-card deck.
- **Free Cells (`0..3`):** 4 empty single-card reserve cells.
- **Foundations (`4..7`):** Completed 13-card same-suit K → A runs sweep here automatically.
- **Tableau (`8..14`):** 7 columns (`[8, 8, 8, 7, 7, 7, 7]`, first 4 cols have 3 face-down cards); build down in the same suit; any face-up stack moves; Kings only fill empty columns.

---

## 3. Eatscript Implementation Mapping

Defined in [games/scorpion.eats](../../../games/scorpion.eats): `sch_deal`, `sch_eval`, `sch_pick`, `sch_drop`, `sch_te`, `sch_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 2026`, replay-verified by `solcli`).

---

## 5. References

- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
