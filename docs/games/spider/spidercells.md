---
id: "spidercells"
name: "SpiderCells"
aka: []
family: "Spider"
ancestor: "spider_4_suits"
decks: 1
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/spider.eats"
video: null
---

# SpiderCells

> **One-line summary:** FreeCell meets Spider — all 52 cards open across 8 columns with 4 Free Cells, building down in alternating colors to assemble four 13-card K-to-A runs.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `spidercells` |
| **Family** | [Spider](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open |
| **Status** | `implemented` *(documented; verified seed `2026`)* |
| **Eatscript Source** | [games/spider.eats](../../../games/spider.eats) |
| **Play Online** | [Play SpiderCells](https://solitaireengine.org/?game=spidercells) |

---

## 1. History & Lineage

*SpiderCells* fuses [FreeCell](../freecell/freecell.md)'s 4-cell open layout with [Spider](./spider.md)'s completed-run victory mechanic `[WolterSolitaire]`, `[PySolFC]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Deck(s):** 1 standard 52-card deck.
- **Free Cells (`0..3`):** 4 empty single-card cells.
- **Foundations (`4..7`):** Completed 13-card alternating-color King-to-Ace runs sweep here automatically.
- **Tableau (`8..15`):** 8 open columns (`[7, 7, 7, 7, 6, 6, 6, 6]`); build down in alternating colors; ordered alternating-color runs move together; any card fills empty columns.

---

## 3. Eatscript Implementation Mapping

Defined in [games/spider.eats](../../../games/spider.eats): `spc_eval`, `spc_pick`, `spc_drop`, `spc_te`, `spc_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 2026`, replay-verified by `solcli`).

---

## 5. References

- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
