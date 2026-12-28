---
id: "robert"
name: "Robert"
aka: []
family: "Golf"
ancestor: "golf"
decks: 1
info_type: "half_open"
mechanic: "clearing"
status: "implemented"
eatscript: "../../../games/golf.eats"
video: null
---

# Robert

> **One-line summary:** Minimalist one-deck Golf cousin — turn Stock to Waste 1 at a time (2 redeals) and play onto 1 Foundation by ±1 rank wrapping K ↔ A.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `robert` |
| **Family** | [Golf](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed solver-blocked)* |
| **Eatscript Source** | [games/golf.eats](../../../games/golf.eats) |
| **Play Online** | [Play Robert](https://solitaireengine.org/?game=robert) |

---

## 1. History & Lineage

*Robert* distills *Golf*'s ±1 wrapping foundation loop down to a pure Stock-and-Waste three-pass patience with no tableau `[WolterSolitaire]`, `[PySolFC]`, `[SolSuite]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 1 standard 52-card deck (52 cards).
- **Foundation (`0`):** 1 starter card dealt face-up.
- **Waste (`1`):** Empty.
- **Stock (`2`):** 51 cards face-down.

### Play Mechanics
- Turn 1 card from Stock to Waste; play the top of Waste onto the Foundation if ±1 rank regardless of suit (**wrapping K ↔ A**).
- Up to **2 redeals** (3 passes total).

---

## 3. Eatscript Implementation Mapping

Defined in [games/golf.eats](../../../games/golf.eats): `rob_deal`, `rob_eval`, `rob_pick`, `rob_drop`, `rob_click`, `rob_stock`, `rob_status`.

---

## 4. Solver Considerations

- **Seed Status:** `placeholder` (`demo_seed: 2026`) — **Solver blocker:** 0/1,150 seeds solved via `solveScriptedBoard`; ultra-low natural win rate in 3 passes through a single waste pile; needs a fast native solver to scan 5k–20k seeds.

---

## 5. References

- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
