---
id: "gold_rush"
name: "Gold Rush"
aka: []
family: "Klondike"
ancestor: "klondike_draw_3"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/klondike.eats"
video: null
---

# Gold Rush

> **One-line summary:** Klondike with a shrinking Stock draw — 3 cards per click on pass 1, 2 on pass 2, and 1 on pass 3 (2 redeals total).

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `gold_rush` |
| **Family** | [Klondike](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; verified seed `25`)* |
| **Eatscript Source** | [games/klondike.eats](../../../games/klondike.eats) |
| **Play Online** | [Play Gold Rush](https://solitaireengine.org/?game=gold_rush) |

---

## 1. History & Lineage

*Gold Rush* replaces [Klondike](./klondike.md)'s fixed draw with three progressively finer passes (`3 → 2 → 1`), rewarding careful Stock management `[WolterSolitaire]`, `[PySolFC]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Deck(s):** 1 standard 52-card deck.
- **Foundations (`2..5`):** 4 piles building up in suit A → K.
- **Tableau (`6..12`):** Standard 1–7 Klondike triangle (28 cards, top face-up); build down alternating colors; Kings only in empty columns.
- **Stock (`0`) & Waste (`1`):** 3 passes (2 redeals) — draw **3** on pass 1, **2** on pass 2, and **1** on pass 3.

---

## 3. Eatscript Implementation Mapping

Defined in [games/klondike.eats](../../../games/klondike.eats): `gr_on_deal`, `gr_stock`, `klondike_eval`, `klondike_can_pick`, `klondike_can_drop`, `klondike_on_turn_end`, `klondike_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 25`, replay-verified by `solcli`).

---

## 5. References

- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
