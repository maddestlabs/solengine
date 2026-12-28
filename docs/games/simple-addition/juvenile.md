---
id: "juvenile"
name: "Juvenile"
aka: []
family: "Simple Addition"
ancestor: "fourteens"
decks: 2
info_type: "open"
mechanic: "pairing"
status: "implemented"
eatscript: "../../../games/simple_addition.eats"
video: null
---

# Juvenile

> **One-line summary:** Two-deck open variation of Fourteen Out — 16 columns of 6 plus an 8-card Reserve; clear exposed top-card pairs summing to 14.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `juvenile` |
| **Family** | [Simple Addition](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/simple_addition.eats](../../../games/simple_addition.eats) |
| **Play Online** | [Play Juvenile](https://solitaireengine.org/?game=juvenile) |

---

## 1. History & Lineage

*Juvenile* scales *Fourteen Out* (`fourteens`) to two standard decks, dealing all 104 cards face-up into sixteen 6-card columns and an 8-card reserve `[WolterSolitaire]`, `[PySolFC]`, `[SolSuite]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Discard (`0`):** Cleared pairs.
- **Columns (`1..16`):** 16 columns × 6 cards each, all face-up (96 cards).
- **Reserve (`17`):** 8 face-up cards.

### Play Mechanics
- Remove any pair of exposed top cards summing to **14** (`A+K`, `2+Q`, `3+J`, `4+10`, `5+9`, `6+8`, `7+7`).

---

## 3. Eatscript Implementation Mapping

Defined in [games/simple_addition.eats](../../../games/simple_addition.eats): `sa_eval`, `juv_pick`, `sa_no_drop`, `juv_can_target`, `juv_on_target`, `juv_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 41` replay-verified via `solcli`).

---

## 5. References

- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
