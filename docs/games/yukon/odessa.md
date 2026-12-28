---
id: "odessa"
name: "Odessa"
aka: []
family: "Yukon"
ancestor: "russian_solitaire"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/yukon.eats"
video: null
---

# Odessa

> **One-line summary:** Russian Solitaire variant with 3 face-down cards at the top of every column ([6, 8, 8, 8, 8, 8, 6] deal), building down in suit with free-stack moves.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `odessa` |
| **Family** | [Yukon](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; verified seed `17`)* |
| **Eatscript Source** | [games/yukon.eats](../../../games/yukon.eats) |
| **Play Online** | [Play Odessa](https://solitaireengine.org/?game=odessa) |

---

## 1. History & Lineage

*Odessa* reshapes [Russian Solitaire](./russian-solitaire.md) by placing three face-down rows uniformly across all seven columns `[WolterSolitaire]`, `[PySolFC]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Deck(s):** 1 standard 52-card deck.
- **Foundations (`0..3`):** 4 piles building up in suit A → K.
- **Tableau (`4..10`):** 7 columns dealt `[6, 8, 8, 8, 8, 8, 6]`, with the bottom 3 cards of every column face-down and the rest face-up; build down in the same suit; any face-up stack moves; only Kings fill empty columns.

---

## 3. Eatscript Implementation Mapping

Defined in [games/yukon.eats](../../../games/yukon.eats): `odessa_deal`, `yukon_eval`, `yukon_can_pick`, `yukon_drop_suit`, `yukon_on_turn_end`, `yukon_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 17`, replay-verified by `solcli`).

---

## 5. References

- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
