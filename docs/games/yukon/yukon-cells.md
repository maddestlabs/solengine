---
id: "yukon_cells"
name: "Yukon Cells"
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

# Yukon Cells

> **One-line summary:** Classic Yukon Solitaire enhanced with 2 single-card Free Cells — move any face-up stack onto alternating-color +1 cards, Kings only in empty columns.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `yukon_cells` |
| **Family** | [Yukon](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; verified seed `2026`)* |
| **Eatscript Source** | [games/yukon.eats](../../../games/yukon.eats) |
| **Play Online** | [Play Yukon Cells](https://solitaireengine.org/?game=yukon_cells) |

---

## 1. History & Lineage

*Yukon Cells* pairs [Yukon](./yukon.md)'s unrestricted free-stack movement with two empty single-card Free Cells `[WolterSolitaire]`, `[PySolFC]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Deck(s):** 1 standard 52-card deck.
- **Free Cells (`0..1`):** 2 empty single-card reserve cells.
- **Foundations (`2..5`):** 4 piles building up in suit A → K.
- **Tableau (`6..12`):** Standard 7-column Yukon deal (`[1, 6, 7, 8, 9, 10, 11]`, `0..6` face-down); build down in alternating colors; any face-up card moves with everything on top of it; only Kings fill empty columns.

---

## 3. Eatscript Implementation Mapping

Defined in [games/yukon.eats](../../../games/yukon.eats): `ykcell_deal`, `ykcell_eval`, `ykcell_pick`, `ykcell_drop_alt`, `yk_col_te`, `yk_col_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 2026`, replay-verified by `solcli`).

---

## 5. References

- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
