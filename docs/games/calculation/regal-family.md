---
id: "regal_family"
name: "Regal Family"
aka: []
family: "Calculation"
ancestor: "calculation"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/calculation.eats"
video: null
---

# Regal Family

> **One-line summary:** Asymmetric two-deck 20-pile patience — H/C/S build DOWN from 10 wrapping to Jack, Diamonds build one UP (A–K) and one DOWN (J wrapping to Q), with 20-card Stock deals and endgame up/down-by-suit tableau building.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `regal_family` |
| **Family** | Calculation |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; verified seed `2026`)* |
| **Eatscript Source** | [games/calculation.eats](../../../games/calculation.eats) |
| **Play Online** | [Play Regal Family](https://solitaireengine.org/?game=regal_family) |

---

## 1. History & Lineage

*Regal Family* arranges twenty tableau piles around eight asymmetric wrapping foundations whose court cards finish in royal pairs `[PySolFC]`, `[SolSuite]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Foundations (`2..9`):**
  - Hearts, Clubs, and Spades (`2..7`, 2 each): build **DOWN in suit from 10 → A → K → Q → J** (wrapping A → K).
  - Diamonds (`8..9`): one builds **UP in suit A → K**, the other builds **DOWN in suit J → A → K → Q**.
- **Tableau (`10..29`):** 20 piles × 1 open card each; Stock (`0`, 84 cards) deals 1 card onto each of the 20 piles. Once Stock is empty, single cards may build **UP or DOWN in suit** (wrapping A ↔ K) between tableau piles.

---

## 3. Eatscript Implementation Mapping

Defined in [games/calculation.eats](../../../games/calculation.eats): `rfm_eval`, `rfm_pick`, `rfm_drop`, `rfm_stock`, `swr_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 2026`, replay-verified by `solcli`).

---

## 5. References

- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).
