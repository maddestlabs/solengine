---
id: "falling_star"
name: "Falling Star"
aka: []
family: "Terrace"
ancestor: "terrace"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/terrace.eats"
video: null
---

# Falling Star

> **One-line summary:** Tighter two-deck Terrace cousin of Blondes and Brunettes — 8 auto-refilling tableau columns and an 11-card foundation-only "Stars" Reserve.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `falling_star` |
| **Family** | Terrace |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/terrace.eats](../../../games/terrace.eats) |
| **Play Online** | [Play Falling Star](https://solitaireengine.org/?game=falling_star) |

---

## 1. History & Lineage

*Falling Star* tightens *Blondes and Brunettes* by shrinking the tableau from nine columns to **eight** while expanding the foundation-only reserve ("the stars") to **11 cards** `[SolSuite]`, `[PySolFC]`, `[WolterSolitaire]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Stock (`0`):** 84 cards face-down.
- **Waste (`1`):** Empty.
- **Foundations (`2..9`):** 8 piles; 1 random starter card dealt to Foundation `2` sets `BASE_RANK`. Build up in **alternating colors**, wrapping K → A.
- **Tableau (`10..17`):** 8 columns × 1 card each, face-up.
- **Stars Reserve (`18`):** 11 face-up cards; top card plays **only to Foundations**.

### Play Mechanics
- **Tableau Build:** Build down in **alternating colors**, wrapping A → K; **single card** moves only.
- **Empty Columns:** **Auto-refill** from Waste (or Stock if Waste is empty).
- **Stock / Redeals:** Draw 1 card to Waste; **0 redeals**.

---

## 3. Eatscript Implementation Mapping

Defined in [games/terrace.eats](../../../games/terrace.eats): `fs2_deal`, `fs2_eval`, `fs2_pick`, `fs2_drop`, `t2_stock`, `fs2_te`, `t2_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 2026` replay-verified via `solcli`).

---

## 5. References

- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
