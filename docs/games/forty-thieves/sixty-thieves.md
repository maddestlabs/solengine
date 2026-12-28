---
id: "sixty_thieves"
name: "Sixty Thieves"
aka: []
family: "Forty Thieves"
ancestor: "forty_thieves"
decks: 3
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/forty_thieves.eats"
video: null
---

# Sixty Thieves

> **One-line summary:** 3-deck Forty Thieves variant — 12 × 5 (open), same suit building, single card.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `sixty_thieves` |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 3 (156 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` *(documented; seed audit pending)* |
| **Eatscript Source** | [games/forty_thieves.eats](../../../games/forty_thieves.eats) |
| **Play Online** | [Play Sixty Thieves](https://solitaireengine.org/?game=sixty_thieves) |

---

## 1. History & Lineage

- **Inventor:** Thomas Warfield (created for *Pretty Good Solitaire*) `[GoodsolPGS]`.
Three-deck (156-card) expansion of Forty Thieves dealing 60 cards across 12 columns of 5 `[WolterSolitaire]`, `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck(s):** 3 standard 52-card decks (156 cards).
- **Stock (`0`):** 96 cards face-down.
- **Waste (`1`):** Empty.
- **Foundations (`2..13`):** 12 piles (12 piles, suit-up A→K).
- **Tableau (`14..25`):** 12 × 5 (open).

### Play Mechanics
- **Foundations:** 12 piles, suit-up A→K.
- **Tableau Build:** Down in **Same suit**.
- **Group Move:** **Single card**.
- **Empty Columns:** **Any card**.
- **Stock / Redeals:** Draw 1 to Waste; **0 redeals**.

### Rule Ambiguities & SolEngine Conventions

| Rule Point | Historical / Regional Variations | SolEngine Convention |
| :--- | :--- | :--- |
| Decks / columns | 3 decks (156 cards), 12 columns of 5, 12 foundations | **3 decks, 12×5, 12 foundations** |

---

## 3. Eatscript Implementation Mapping

### Callbacks & Shared Helpers
Defined in [games/forty_thieves.eats](../../../games/forty_thieves.eats):
- `eval_heuristic`: `st_eval`
- `can_pick`: `st_can_pick`
- `can_drop`: `st_can_drop`
- `on_stock_click`: `ft_on_stock`
- `get_status`: `st_status`

---

## 4. Solver Considerations

- **Seed Status:** Currently `placeholder` (`demo_seed: 2026`); awaiting `solcli find sixty_thieves --write`.

---

## 5. References

- `[WolterSolitaire]` — See [REFERENCES.md](../REFERENCES.md).
- `[GoodsolPGS]` — See [REFERENCES.md](../REFERENCES.md).
