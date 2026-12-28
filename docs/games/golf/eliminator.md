---
id: "eliminator"
name: "Eliminator"
aka: ["Take Away"]
family: "Golf"
ancestor: "golf"
decks: 1
info_type: "open"
mechanic: "clearing"
status: "implemented"
eatscript: "../../../games/golf.eats"
video: null
---

# Eliminator

> **One-line summary:** Open 4-column Golf puzzle (also known as Take Away) — clear all 52 cards from 4 thirteen-card columns onto 6 foundations building ±1 rank (wrapping K ↔ A) regardless of suit.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `eliminator` |
| **Family** | [Golf](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open |
| **Status** | `implemented` *(documented; verified seed `13`)* |
| **Eatscript Source** | [games/golf.eats](../../../games/golf.eats) |
| **Play Online** | [Play Eliminator](https://solitaireengine.org/?game=eliminator) |

---

## 1. History & Lineage

*Eliminator* (titled *Take Away* in `[PySolFC]`) adapts [Golf](./golf.md) into a pure-skill, no-stock puzzle with four deep 13-card columns and six flexible foundations `[WolterSolitaire]`, `[PySolFC]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Deck(s):** 1 standard 52-card deck.
- **Foundations (`2..7`):** 6 empty piles; any exposed card may start an empty foundation; build ±1 in rank (wrapping K ↔ A) regardless of suit.
- **Tableau (`8..11`):** 4 open columns × 13 cards (52 cards); top cards only play to Foundations; no tableau building.

---

## 3. Eatscript Implementation Mapping

Defined in [games/golf.eats](../../../games/golf.eats): `elim_eval`, `elim_pick`, `elim_drop`, `elim_click`, `elim_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 13`, replay-verified by `solcli`).

---

## 5. References

- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
