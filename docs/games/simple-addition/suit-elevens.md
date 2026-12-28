---
id: "suit_elevens"
name: "Suit Elevens"
aka: []
family: "Simple Addition"
ancestor: "elevens"
decks: 1
info_type: "half_open"
mechanic: "pairing"
status: "implemented"
eatscript: "../../../games/simple_addition.eats"
video: null
---

# Suit Elevens

> **One-line summary:** Same-suit Elevens on a 3×5 grid — clear same-suit pairs summing to 11 (A+10 through 5+6) or same-suit J-Q-K triples, auto-refilling from Stock.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `suit_elevens` |
| **Family** | [Simple Addition](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; verified seed `26`)* |
| **Eatscript Source** | [games/simple_addition.eats](../../../games/simple_addition.eats) |
| **Play Online** | [Play Suit Elevens](https://solitaireengine.org/?game=suit_elevens) |

---

## 1. History & Lineage

*Suit Elevens* expands [Elevens](./elevens.md) from a 3×3 to a 3×5 grid while requiring every cleared pair or J-Q-K triple to share the same suit `[WolterSolitaire]`, `[PySolFC]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Deck(s):** 1 standard 52-card deck.
- **Discard (`0`):** Cleared cards.
- **Tableau (`1..15`):** 3×5 grid of 15 open cards; pair same-suit cards summing to 11 (`A+10`, `2+9`, `3+8`, `4+7`, `5+6`) or click any court card in a same-suit `J-Q-K` triple.
- **Stock (`16`):** 37 cards automatically refilling empty grid slots.

---

## 3. Eatscript Implementation Mapping

Defined in [games/simple_addition.eats](../../../games/simple_addition.eats): `sel_pick`, `sel_can_target`, `sel_on_target`, `sel_click`, `sel_te`, `sa_eval`, `sa_status_52`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 26`, replay-verified by `solcli`).

---

## 5. References

- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
