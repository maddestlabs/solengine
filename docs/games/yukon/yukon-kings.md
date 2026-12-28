---
id: "yukon_kings"
name: "Yukon Kings"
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

# Yukon Kings

> **One-line summary:** Foundationless Yukon variant — sort all 52 cards on the 7 tableau columns into descending alternating-color sequences anchored by Kings, with Kings wrapping onto Aces.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `yukon_kings` |
| **Family** | [Yukon](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; verified seed `30`)* |
| **Eatscript Source** | [games/yukon.eats](../../../games/yukon.eats) |
| **Play Online** | [Play Yukon Kings](https://solitaireengine.org/?game=yukon_kings) |

---

## 1. History & Lineage

*Yukon Kings* removes foundations from [Yukon](./yukon.md) and allows Kings to wrap directly onto opposite-color Aces so the entire deck can be sorted on the tableau `[WolterSolitaire]`, `[PySolFC]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Deck(s):** 1 standard 52-card deck.
- **Foundations:** None (cards remain on the Tableau).
- **Tableau (`4..10`):** Standard 7-column Yukon deal (`[1, 6, 7, 8, 9, 10, 11]`, `0..6` face-down); build down in alternating colors with **Kings allowed on Aces**; any face-up stack moves; only Kings fill empty columns. Win when all 52 cards are face-up in valid descending alternating-color sequences anchored by Kings.

---

## 3. Eatscript Implementation Mapping

Defined in [games/yukon.eats](../../../games/yukon.eats): `ykk_eval`, `yukon_can_pick`, `ykk_drop`, `yukon_on_turn_end`, `ykk_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 30`, replay-verified by `solcli`).

---

## 5. References

- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
