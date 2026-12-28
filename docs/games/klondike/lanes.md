---
id: "lanes"
name: "Lanes"
aka: []
family: "Klondike"
ancestor: "klondike_draw_1"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/klondike.eats"
video: null
---

# Lanes

> **One-line summary:** One-deck Klondike cousin — 4 Aces pre-placed, 6 × 3 open tableau, single-card alternating-color moves, any card on spaces, Draw 1 with 1 redeal.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `lanes` |
| **Family** | [Klondike](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/klondike.eats](../../../games/klondike.eats) |
| **Play Online** | [Play Lanes](https://solitaireengine.org/?game=lanes) |

---

## 1. History & Lineage

*Lanes* deals all four Aces to the foundations and 18 open cards into six 3-card columns, replacing *Klondike*'s stack moves with strict single-card movement `[SolSuite]`, `[PySolFC]`, `[WolterSolitaire]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 1 standard 52-card deck (52 cards).
- **Stock (`0`):** 30 cards face-down.
- **Waste (`1`):** Empty.
- **Foundations (`2..5`):** All 4 Aces pre-placed face-up (suit-up to King).
- **Tableau (`6..11`):** 6 columns × 3 cards each, all face-up (18 cards).

### Play Mechanics
- **Tableau Build:** Down in **alternating colors**; **single card** moves only; **any card** fills empty columns.
- **Stock / Redeals:** Draw 1 to Waste; **1 redeal** (2 passes total).

### Rule Ambiguities & SolEngine Conventions

| Rule Point | Historical / Regional Variations | SolEngine Convention |
| :--- | :--- | :--- |
| Redeals | 1 redeal / 2 passes (SolSuite) vs. 0 redeals (some digital variants) | **1 redeal (2 passes)** via `garg_stock` |

---

## 3. Eatscript Implementation Mapping

Defined in [games/klondike.eats](../../../games/klondike.eats): `ba_eval`, `ln_deal`, `ln_can_pick`, `ba_can_drop`, `garg_stock`, `klondike_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 9` replay-verified via `solcli`).

---

## 5. References

- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
