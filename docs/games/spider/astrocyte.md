---
id: "astrocyte"
name: "Astrocyte"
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

# Astrocyte

> **One-line summary:** Compressed two-deck Spider with 4 Free Cells — 8 columns of 8 cards (top face-up) building down regardless of suit with movable same-suit runs and 8-card Stock deals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `astrocyte` |
| **Family** | [Spider](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented & seed verified)* |
| **Eatscript Source** | [games/spider.eats](../../../games/spider.eats) |
| **Play Online** | [Play Astrocyte](https://solitaireengine.org/?game=astrocyte) |

---

## 1. History & Lineage

*Astrocyte* compresses two-deck [Spider (4 Suits)](./spider.md) into eight deeper columns assisted by four single-card Free Cells `[WolterSolitaire]`, `[PySolFC]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Foundations (`2..9`):** Completed 13-card K → A same-suit runs sweep here automatically.
- **Tableau (`10..17`):** 8 columns × 8 cards (top face-up); build down regardless of suit; same-suit descending runs move together; any card fills empty spaces.
- **Free Cells (`18..21`):** 4 single-card temporary holding cells.
- **Stock (`0`):** 40 cards; deals 1 face-up card onto each of the 8 columns (all 8 columns must be non-empty).

---

## 3. Eatscript Implementation Mapping

Defined in [games/spider.eats](../../../games/spider.eats): `ast_deal`, `ast_eval`, `ast_pick`, `ast_drop`, `ast_stock`, `ast_te`, `bt_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (replay-verified solvable seed: `38`).

---

## 5. References

- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
