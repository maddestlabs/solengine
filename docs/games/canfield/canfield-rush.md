---
id: "canfield_rush"
name: "Canfield Rush"
aka: []
family: "Canfield"
ancestor: "canfield"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/canfield.eats"
video: null
---

# Canfield Rush

> **One-line summary:** Canfield with shrinking Stock draw — 3 cards per click on pass 1, 2 on pass 2, and 1 on pass 3 (2 redeals total).

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `canfield_rush` |
| **Family** | [Canfield](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; verified seed `9`)* |
| **Eatscript Source** | [games/canfield.eats](../../../games/canfield.eats) |
| **Play Online** | [Play Canfield Rush](https://solitaireengine.org/?game=canfield_rush) |

---

## 1. History & Lineage

*Canfield Rush* applies the shrinking `3 → 2 → 1` Stock draw of [Gold Rush](../klondike/gold-rush.md) to classic [Canfield](./canfield.md) `[WolterSolitaire]`, `[PySolFC]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Deck(s):** 1 standard 52-card deck.
- **Foundations (`2..5`):** 4 piles building up in suit wrapping from the dealt base rank.
- **Reserve (`6`):** 13 cards (top face-up); automatically refills empty tableau spaces.
- **Tableau (`7..10`):** 4 single-card columns building down in alternating colors (wrapping); whole columns move together; any card fills empty columns once Reserve is empty.
- **Stock (`0`) & Waste (`1`):** 3 passes (2 redeals) — draw **3** on pass 1, **2** on pass 2, and **1** on pass 3.

---

## 3. Eatscript Implementation Mapping

Defined in [games/canfield.eats](../../../games/canfield.eats): `cfr_on_deal`, `cfr_stock`, `canfield_eval`, `canfield_can_pick`, `canfield_drop_alt`, `canfield_on_turn_end`, `canfield_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 9`, replay-verified by `solcli`).

---

## 5. References

- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
