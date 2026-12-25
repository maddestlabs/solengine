---
id: "house_of_commons"
name: "House of Commons"
aka: []
family: "Gaps"
ancestor: "gaps"
decks: 1
info_type: "open"
mechanic: "sequence"
status: "implemented"
eatscript: "../../../games/gaps.eats"
video: null
---

# House of Commons

> **One-line summary:** Stripped-deck Montana (Gaps) played with cards 2 through 10 only (J, Q, K excluded; 4 Aces removed as gaps) across a 4×10 grid with 1 shuffle redeal.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `house_of_commons` |
| **Family** | [Gaps](./README.md) |
| **Decks** | 1 stripped (40 cards: A–10; 4 Aces removed as gaps) |
| **Information Model** | Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/gaps.eats](../../../games/gaps.eats) |
| **Play Online** | [Play House of Commons](https://solitaireengine.org/?game=house_of_commons) |

---

## 1. History & Lineage

*House of Commons* is a brisk stripped-deck adaptation of [Gaps](./gaps.md) (*Montana*) removing the royal court cards (Jacks, Queens, and Kings) to leave 36 playing cards (2–10) and 4 gaps across a 4×10 grid `[PySolFC]`, `[SolSuite]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 1 stripped 40-card deck (`exclude_ranks: [11, 12, 13]`).
- **4×10 Grid (`1..40`):** All 40 cards dealt face-up; the 4 Aces are immediately extracted to Zone `0`, creating 4 gaps.
- **Redeal (`41`):** 1 shuffle redeal permitted (keeps locked `2..N` prefixes anchored and leaves 1 gap after each prefix).

### Play Mechanics
- Fill any leftmost gap with a `2`, and any other gap with the next rank in the same suit as its left neighbor (gaps behind `10`s are dead).
- **Victory:** All 4 suits arranged `2..10` in columns 1–9 of each row (36 locked cards).

---

## 3. Eatscript Implementation Mapping

Defined in [games/gaps.eats](../../../games/gaps.eats): `hoc_on_deal`, `hoc_eval`, `hoc_pick`, `hoc_drop`, `hoc_redeal`, `hoc_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 41` replay-verified via `solcli`).

---

## 5. References

- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).
