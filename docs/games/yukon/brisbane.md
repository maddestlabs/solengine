---
id: "brisbane"
name: "Brisbane"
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

# Brisbane

> **One-line summary:** Yukon variant with a shifted [4, 5, 6, 7, 9, 10, 11] deal where tableau columns build down regardless of suit, Kings only to empty columns.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `brisbane` |
| **Family** | [Yukon](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; verified seed `2026`)* |
| **Eatscript Source** | [games/yukon.eats](../../../games/yukon.eats) |
| **Play Online** | [Play Brisbane](https://solitaireengine.org/?game=brisbane) |

---

## 1. History & Lineage

*Brisbane* adapts [Yukon](./yukon.md) with a redistributed seven-column tableau and unrestricted any-suit descending builds `[WolterSolitaire]`, `[PySolFC]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Deck(s):** 1 standard 52-card deck.
- **Foundations (`0..3`):** 4 piles building up in suit A → K.
- **Tableau (`4..10`):** 7 columns dealt `[4, 5, 6, 7, 9, 10, 11]` with `0..6` face-down cards; build down regardless of suit; any face-up stack moves; only Kings fill empty columns.

---

## 3. Eatscript Implementation Mapping

Defined in [games/yukon.eats](../../../games/yukon.eats): `bris_deal`, `yukon_eval`, `yukon_can_pick`, `bris_drop`, `yukon_on_turn_end`, `yukon_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 2026`, replay-verified by `solcli`).

---

## 5. References

- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
