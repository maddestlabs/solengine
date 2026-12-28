---
id: "ceiling_fan"
name: "Ceiling Fan"
aka: []
family: "Fan"
ancestor: "the_fan"
decks: 1
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/fan.eats"
video: null
---

# Ceiling Fan

> **One-line summary:** Accessible alternating-color Fan variant with 18 open fans (sixteen of 3, two of 2), Kings only to empty spaces, and 2 gather-and-redeal passes.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `ceiling_fan` |
| **Family** | [Fan](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open |
| **Status** | `implemented` *(documented; verified seed `2026`)* |
| **Eatscript Source** | [games/fan.eats](../../../games/fan.eats) |
| **Play Online** | [Play Ceiling Fan](https://solitaireengine.org/?game=ceiling_fan) |

---

## 1. History & Lineage

*Ceiling Fan* combines [The Fan](./the-fan.md)'s 18-fan layout and Kings-only spaces with alternating-color building and two redeals `[WolterSolitaire]`, `[PySolFC]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Deck(s):** 1 standard 52-card deck.
- **Foundations (`2..5`):** 4 piles building up in suit A → K.
- **Tableau (`6..23`):** 18 open fans (`16×3 + 2×2`); build down in alternating colors (single cards); only Kings fill empty spaces.
- **Redeal (`0`):** Up to 2 gather-and-redeal passes into open piles of 3.

---

## 3. Eatscript Implementation Mapping

Defined in [games/fan.eats](../../../games/fan.eats): `cfn_deal`, `cfn_eval`, `cfn_pick`, `cfn_drop`, `cfn_stock`, `ffn_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 2026`, replay-verified by `solcli`).

---

## 5. References

- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
