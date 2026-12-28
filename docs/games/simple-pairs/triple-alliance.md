---
id: "triple_alliance"
name: "Triple Alliance"
aka: []
family: "Simple Pairs"
ancestor: "simple_pairs"
decks: 1
info_type: "open"
mechanic: "clearing"
status: "implemented"
eatscript: "../../../games/simple_pairs.eats"
video: null
---

# Triple Alliance

> **One-line summary:** Open 1-deck fan-clearing puzzle — clear 17 consecutive wrapping rank triples (e.g. 5–6–7 or Q–K–A) from 18 open fans via 3 staging cells until only 1 card remains.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `triple_alliance` |
| **Family** | [Simple Pairs](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/simple_pairs.eats](../../../games/simple_pairs.eats) |
| **Play Online** | [Play Triple Alliance](https://solitaireengine.org/?game=triple_alliance) |

---

## 1. History & Lineage

*Triple Alliance* is an open-information single-deck fan-clearing puzzle where exposed cards are removed in triplets of three consecutive wrapping ranks until a single card remains `[PySolFC]`, `[SolSuite]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 1 standard 52-card deck (all 52 cards open, no stock).
- **Fans (`4..21`):** 18 face-up fans — sixteen fans of 3 cards and two fans of 2 cards; top card of each fan is playable.
- **Staging Cells (`1..3`) & Discard (`0`):** Move any 3 exposed cards of consecutive ranks (wrapping A ↔ K, e.g., `K-A-2` or `Q-K-A`) into the 3 staging cells; once all 3 cells are filled with a valid triple, they automatically clear to Discard (`0`).
- **Victory:** 51 cards discarded (1 card remaining on the board).

---

## 3. Eatscript Implementation Mapping

Defined in [games/simple_pairs.eats](../../../games/simple_pairs.eats): `ta_circ_dist`, `ta_triple_ok`, `ta_eval`, `ta_pick`, `ta_drop`, `ta_te`, `ta_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 2026` replay-verified via `solcli`).

---

## 5. References

- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).
