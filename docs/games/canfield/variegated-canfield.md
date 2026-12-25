---
id: "variegated_canfield"
name: "Variegated Canfield"
aka: []
family: "Canfield"
ancestor: "canfield"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/canfield.eats"
video: null
---

# Variegated Canfield

> **One-line summary:** Two-deck Canfield with all 8 Aces pre-placed, a 13-card Reserve (top face-up), 5 auto-refilling tableau columns, Draw 3 with 2 redeals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `variegated_canfield` |
| **Family** | [Canfield](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/canfield.eats](../../../games/canfield.eats) |
| **Play Online** | [Play Variegated Canfield](https://solitaireengine.org/?game=variegated_canfield) |

---

## 1. History & Lineage

*Variegated Canfield* expands *Canfield* to two decks with all eight Aces pre-dealt to the foundations, a 13-card reserve, five tableau columns, and three passes through the stock `[SolSuite]`, `[PySolFC]`, `[WolterSolitaire]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Stock (`0`):** 78 cards face-down.
- **Waste (`1`):** Empty.
- **Foundations (`2..9`):** All 8 Aces pre-placed face-up; build up in suit to King.
- **Tableau (`10..14`):** 5 columns × 1 card each, face-up.
- **Reserve (`15`):** 13 cards (top card face-up).

### Play Mechanics
- **Foundations:** Build up in suit from Ace to King.
- **Tableau Build:** Build down in **alternating colors**; **ordered runs** move together.
- **Empty Columns:** **Auto-refill** from Reserve (or Waste once Reserve is empty).
- **Stock / Redeals:** Draw 3 cards to Waste; **2 redeals** (3 passes total).

---

## 3. Eatscript Implementation Mapping

Defined in [games/canfield.eats](../../../games/canfield.eats): `vc_deal`, `vc_eval`, `vc_pick`, `vc_drop`, `vc_stock`, `vc_te`, `sd_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 48` replay-verified via `solcli`).

---

## 5. References

- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
