---
id: "lady_palk"
name: "Lady Palk"
aka: ["Avenue"]
family: "Forty Thieves"
ancestor: "diplomat"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/forty_thieves.eats"
video: null
---

# Lady Palk

> **One-line summary:** Two-deck Diplomat cousin — 8 × 4 face-up tableau built down regardless of suit with ordered sequence moves, Kings-only empty columns, 0 redeals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `lady_palk` |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/forty_thieves.eats](../../../games/forty_thieves.eats) |
| **Play Online** | [Play Lady Palk](https://solitaireengine.org/?game=lady_palk) |

---

## 1. History & Lineage

*Lady Palk* (also known as *Avenue*) modifies *Diplomat*'s 8×4 any-suit tableau by permitting **ordered descending sequences** to move together while restricting empty columns to **Kings only** `[WolterSolitaire]`, `[PySolFC]`, `[SolSuite]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Stock (`0`):** 72 cards face-down.
- **Waste (`1`):** Empty.
- **Foundations (`2..9`):** 8 empty piles (build up in suit, A → K).
- **Tableau (`10..17`):** 8 columns × 4 cards each, all dealt face-up (32 cards).

### Play Mechanics
- **Foundations:** Build up in suit from Ace to King.
- **Tableau Build:** Build down **regardless of suit**; **ordered descending runs** move together.
- **Empty Columns:** **Kings only** (or valid descending sequences headed by a King).
- **Stock / Redeals:** Draw 1 card to Waste; **0 redeals**.

---

## 3. Eatscript Implementation Mapping

Defined in [games/forty_thieves.eats](../../../games/forty_thieves.eats): `ft_eval_8_any`, `lp_pick`, `lp_drop`, `ft_on_stock`, `ft_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 38` replay-verified via `solcli`).

---

## 5. References

- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
