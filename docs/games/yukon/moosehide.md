---
id: "moosehide"
name: "Moosehide"
aka: []
family: "Yukon"
ancestor: "yukon"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/yukon.eats"
video: null
---

# Moosehide

> **One-line summary:** Yukon variant where tableau columns build down onto any suit EXCEPT the same suit (3 valid suits per rank), Kings only to empty columns.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `moosehide` |
| **Family** | [Yukon](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; verified seed `2026`)* |
| **Eatscript Source** | [games/yukon.eats](../../../games/yukon.eats) |
| **Play Online** | [Play Moosehide](https://solitaireengine.org/?game=moosehide) |

---

## 1. History & Lineage

*Moosehide* sits midway between [Yukon](./yukon.md) and any-suit building: cards build down on any non-matching suit `[WolterSolitaire]`, `[PySolFC]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Deck(s):** 1 standard 52-card deck.
- **Foundations (`0..3`):** 4 piles building up in suit A → K.
- **Tableau (`4..10`):** Standard 7-column Yukon deal (`[1, 6, 7, 8, 9, 10, 11]`, `0..6` face-down); build down onto any card of a **different suit** (same color allowed if different suit); any face-up stack moves; only Kings fill empty columns.

---

## 3. Eatscript Implementation Mapping

Defined in [games/yukon.eats](../../../games/yukon.eats): `yukon_eval`, `yukon_can_pick`, `moose_drop`, `yukon_on_turn_end`, `yukon_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 2026`, replay-verified by `solcli`).

---

## 5. References

- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
