---
id: "box_fan"
name: "Box Fan"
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

# Box Fan

> **One-line summary:** Open 16-fan solitaire (four fans of 4 and twelve fans of 3) building down in alternating colors, Kings only to empty spaces, no redeals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `box_fan` |
| **Family** | [Fan](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open |
| **Status** | `implemented` *(documented; verified seed `4`)* |
| **Eatscript Source** | [games/fan.eats](../../../games/fan.eats) |
| **Play Online** | [Play Box Fan](https://solitaireengine.org/?game=box_fan) |

---

## 1. History & Lineage

*Box Fan* adapts [The Fan](./the-fan.md) to 16 open piles with alternating-color building `[WolterSolitaire]`, `[PySolFC]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Deck(s):** 1 standard 52-card deck.
- **Foundations (`2..5`):** 4 piles building up in suit A → K.
- **Tableau (`6..21`):** 16 open fans (four of 4, twelve of 3); build down in alternating colors (single cards); only Kings fill empty spaces; 0 redeals.

---

## 3. Eatscript Implementation Mapping

Defined in [games/fan.eats](../../../games/fan.eats): `bxf_eval`, `bxf_pick`, `bxf_drop`, `ffn_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 4`, replay-verified by `solcli`).

---

## 5. References

- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
