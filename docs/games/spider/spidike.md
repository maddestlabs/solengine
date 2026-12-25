---
id: "spidike"
name: "Spidike"
aka: []
family: "Spider"
ancestor: "spiderette"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/spider.eats"
video: null
---

# Spidike

> **One-line summary:** Thomas Warfield's Spider/Klondike hybrid — 1–7 triangle with Spider building (down any suit, same-suit runs move, row-deal Stock) and Klondike Ace-to-King suit Foundations.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `spidike` |
| **Family** | [Spider](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; verified seed `60`)* |
| **Eatscript Source** | [games/spider.eats](../../../games/spider.eats) |
| **Play Online** | [Play Spidike](https://solitaireengine.org/?game=spidike) |

---

## 1. History & Lineage

Invented by Thomas Warfield, *Spidike* pairs [Spiderette](./spiderette.md)'s tableau and row-deal Stock with [Klondike](../klondike/klondike.md)'s single-card Ace-to-King suit foundations `[WolterSolitaire]`, `[PySolFC]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Deck(s):** 1 standard 52-card deck.
- **Foundations (`2..5`):** 4 piles building up in suit A → K (single cards).
- **Tableau (`6..12`):** 1–7 triangle (28 cards, top face-up); build down regardless of suit; same-suit descending runs move together; any card fills empty columns.
- **Stock (`0`):** 24 cards; click to deal 1 face-up card onto each of the 7 columns.

---

## 3. Eatscript Implementation Mapping

Defined in [games/spider.eats](../../../games/spider.eats): `spdk_eval`, `spdk_pick`, `spdk_drop`, `spdk_stock`, `spdk_te`, `spdk_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 60`, replay-verified by `solcli`).

---

## 5. References

- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
