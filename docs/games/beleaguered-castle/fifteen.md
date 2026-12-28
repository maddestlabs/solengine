---
id: "fifteen"
name: "Fifteen"
aka: []
family: "Beleaguered Castle"
ancestor: "fortress"
decks: 2
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/beleaguered_castle.eats"
video: null
---

# Fifteen

> **One-line summary:** Two-deck open bidirectional patience — all 104 cards across 15 columns (14×7 + 1×6) building up or down in suit around 4 ascending (A–K) and 4 descending (K–A) Foundations.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `fifteen` |
| **Family** | [Beleaguered Castle](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Open |
| **Status** | `implemented` *(documented; verified seed `2026`)* |
| **Eatscript Source** | [games/beleaguered_castle.eats](../../../games/beleaguered_castle.eats) |
| **Play Online** | [Play Fifteen](https://solitaireengine.org/?game=fifteen) |

---

## 1. History & Lineage

*Fifteen* expands [Fortress](./fortress.md)'s bidirectional in-suit building to two full decks across fifteen open columns with opposing ascending and descending foundations `[WolterSolitaire]`, `[PySolFC]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Foundations (`2..9`):** 4 ascending (A → K in suit) and 4 descending (K → A in suit).
- **Tableau (`10..24`):** 15 open columns (fourteen of 7, one of 6); build up or down in suit (single cards); any card fills empty spaces.

---

## 3. Eatscript Implementation Mapping

Defined in [games/beleaguered_castle.eats](../../../games/beleaguered_castle.eats): `fif_eval`, `fif_pick`, `fif_drop`, `fif_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 2026`, replay-verified by `solcli`).

---

## 5. References

- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
