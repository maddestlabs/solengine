---
id: "blondes_and_brunettes"
name: "Blondes and Brunettes"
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

# Blondes and Brunettes

> **One-line summary:** Two-deck Terrace / Queen of Italy variant — 8 wrapping alternating-color foundations, 9 auto-refilling tableau columns, and a 10-card foundation-only Reserve.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `blondes_and_brunettes` |
| **Family** | Terrace |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed verified)* |
| **Eatscript Source** | [games/terrace.eats](../../../games/terrace.eats) |
| **Play Online** | [Play Blondes and Brunettes](https://solitaireengine.org/?game=blondes_and_brunettes) |

---

## 1. History & Lineage

*Blondes and Brunettes* is a two-deck member of the *Terrace / Queen of Italy* family pairing a 10-card foundation-only reserve with nine auto-refilling tableau columns and alternating-color wrapping foundations `[SolSuite]`, `[PySolFC]`, `[WolterSolitaire]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 2 standard 52-card decks (104 cards).
- **Stock (`0`):** 84 cards face-down.
- **Waste (`1`):** Empty.
- **Foundations (`2..9`):** 8 piles; 1 random starter card dealt to Foundation `2` sets `BASE_RANK`. Build up in **alternating colors**, wrapping K → A.
- **Tableau (`10..18`):** 9 columns × 1 card each, face-up.
- **Reserve (`19`):** 10 face-up cards; top card plays **only to Foundations**.

### Play Mechanics
- **Tableau Build:** Build down in **alternating colors**, wrapping A → K; **single card** moves only.
- **Empty Columns:** **Auto-refill** from Waste (or Stock if Waste is empty).
- **Stock / Redeals:** Draw 1 card to Waste; **0 redeals**.

---

## 3. Eatscript Implementation Mapping

Defined in [games/terrace.eats](../../../games/terrace.eats): `bb2_deal`, `bb2_eval`, `bb2_pick`, `bb2_drop`, `t2_stock`, `bb2_te`, `t2_status`.

---

## 4. Solver Considerations

- **Seed Status:** `verified` (`demo_seed: 2026` replay-verified via `solcli`).

---

## 5. References

- `[SolSuite]` — See [REFERENCES.md](../REFERENCES.md).
- `[PySolFC]` — See [REFERENCES.md](../REFERENCES.md).
- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
