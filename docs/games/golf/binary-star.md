---
id: "binary_star"
name: "Binary Star"
aka: []
family: "Golf"
ancestor: "black_hole"
decks: 2
info_type: "open"
mechanic: "clearing"
status: "implemented"
eatscript: "../../../games/golf.eats"
video: null
---

# Binary Star

> **One-line summary:** Thomas Warfield's two-deck Black Hole cousin — 17 open six-card fans orbiting twin central Stars (Ace of Spades & King of Hearts), clearing ±1 rank (wrapping K ↔ A).

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `binary_star` |
| **Family** | [Golf](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Open |
| **Status** | `implemented` *(documented; verified seed `12`)* |
| **Eatscript Source** | [games/golf.eats](../../../games/golf.eats) |
| **Play Online** | [Play Binary Star](https://solitaireengine.org/?game=binary_star) |

---

## 1. History & Lineage

Invented by Thomas Warfield, *Binary Star* doubles David Parlett's [Black Hole](./black-hole.md) to two decks orbiting twin central foundation stars `[WolterSolitaire]`, `[PySolFC]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Twin Stars (`2..3`):** Central foundations pre-seeded with the Ace of Spades and King of Hearts; build ±1 rank (wrapping K ↔ A) regardless of suit.
- **Orbiting Fans (`4..20`):** 17 open fans of 6 cards arranged in concentric orbits around the Twin Stars; only top cards play; no tableau building.

---

## 3. Eatscript Implementation Mapping

Defined in [games/golf.eats](../../../games/golf.eats): `bstar_deal`, `bstar_layout`, `bstar_eval`, `bstar_pick`, `bstar_drop`, `bstar_click`, `bstar_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 12`, replay-verified by `solcli`).

---

## 5. References

- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
