---
id: "octave"
name: "Octave"
aka: []
family: "Forty Thieves"
ancestor: "forty_thieves"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/forty_thieves.eats"
video: null
---

# Octave

> **One-line summary:** Two-deck patience with 8 pre-placed Aces, 8 columns of 3 building down in alternating colors, Draw 1 in pass 1, and 8 auto-refilling Reserve slots on the single redeal.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `octave` |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/forty_thieves.eats](../../../games/forty_thieves.eats) |
| **Play Online** | [Play Octave](https://solitaireengine.org/?game=octave) |

---

## 1. History & Lineage

*Octave* pairs a classic two-deck alternating-color Forty Thieves pass with a distinctive second-pass twist: on the single redeal, the remaining Stock fans out into eight auto-refilling Reserve slots `[PySolFC]`, `[SolSuite]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Foundations (`2..9`):** All 8 Aces are pre-dealt at the start; build up in suit (A → K).
- **Tableau (`10..17`):** 8 columns × 3 face-up cards each (24 cards); build down in alternating colors (single cards; any card fills empty columns).
- **Stock (`0`), Waste (`1`) & Pass-2 Reserves (`18..25`):** Remaining 72 cards in Stock; Draw 1 to Waste during pass 1. On the 1 redeal, the Waste flips back to Stock and deals 1 face-up card to each of the 8 Pass-2 Reserve slots (`18..25`), which automatically refill from Stock as they are played.

---

## 3. Eatscript Implementation Mapping

Defined in [games/forty_thieves.eats](../../../games/forty_thieves.eats): `oct_deal`, `oct_eval`, `oct_pick`, `oct_drop`, `oct_stock`, `oct_te`, `ft_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 2026` replay-verified via `solcli`).

---

## 5. References

- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).
