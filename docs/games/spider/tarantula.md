---
id: "tarantula"
name: "Tarantula"
aka: []
family: "Spider"
ancestor: "spider_4_suits"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/spider.eats"
video: null
---

# Tarantula

> **One-line summary:** Accessible two-deck Spider variant where any same-COLOR descending sequence may be moved together while completed same-suit K-to-A runs clear to Foundations.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `tarantula` |
| **Family** | [Spider](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; verified seed `21`)* |
| **Eatscript Source** | [games/spider.eats](../../../games/spider.eats) |
| **Play Online** | [Play Tarantula](https://solitaireengine.org/?game=tarantula) |

---

## 1. History & Lineage

*Tarantula* sits midway between [Spider (4 Suits)](./spider.md) and [Black Widow](./black-widow.md), allowing same-color descending sequences to move together while still requiring same-suit runs to clear `[WolterSolitaire]`, `[PySolFC]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Foundations (`2..9`):** Completed 13-card K → A same-suit runs sweep here automatically.
- **Tableau (`10..19`):** 10 columns (`[6, 6, 6, 6, 5, 5, 5, 5, 5, 5]`, top face-up); build down regardless of suit; **same-color** descending runs move together; any card fills empty columns.
- **Stock (`0`):** 50 cards; deals 1 card onto each of the 10 columns (no empty columns allowed).

---

## 3. Eatscript Implementation Mapping

Defined in [games/spider.eats](../../../games/spider.eats): `tar_can_pick`, `bt_eval`, `bt_can_drop`, `bw_on_stock`, `bt_on_turn_end`, `bt_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 21`, replay-verified by `solcli`).

---

## 5. References

- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
