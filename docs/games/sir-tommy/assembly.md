---
id: "assembly"
name: "Assembly"
aka: []
family: "Sir Tommy"
ancestor: "sir_tommy"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/sir_tommy.eats"
---

# Assembly

> **One-line summary:** Numerica / Sir Tommy variant with 4 descending any-suit tableau piles, Waste-only empty fills, and suit-independent A→K Foundations.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `assembly` |
| **Family** | Sir Tommy |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/sir_tommy.eats](../../../games/sir_tommy.eats) |
| **Play Online** | [Play Assembly](https://solitaireengine.org/?game=assembly) |

---

## 1. History & Lineage

- **Lineage:** Structured tableau descendant of [Sir Tommy](./sir-tommy.md) (Numerica family), documented across `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck.
- **Tableau:** 4 open piles, each dealt 1 face-up card.
- **Stock:** Remaining 48 cards face-down.
- **Foundations:** 4 empty piles built up from Ace to King **regardless of suit**.

### Play Mechanics
- **Tableau Building:** Build down by rank **regardless of suit**, moving one card at a time. Empty tableau piles may **only be filled from the Waste pile**.
- **Stock & Waste:** Draw 1 card at a time to Waste; no redeals.
- **Foundations:** Build up from Ace to King regardless of suit.

### Win & Loss Conditions
- **Victory:** All 52 cards built onto the 4 Foundations (A→K regardless of suit).
- **Loss / Deadlock:** Stock exhausted and no legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 48 cards; Draw 1, 0 redeals |
| `1` | Waste | Top card playable; sole source for empty tableau piles |
| `2..5` | Foundations | Build up A→K regardless of suit |
| `6..9` | Tableau | 4 piles of 1; build down by rank regardless of suit |

### Callbacks & Shared Helpers
- `asmb_eval`, `asmb_pick`, `asmb_drop`, `asmb_stock`, and `asmb_status` in [games/sir_tommy.eats](../../../games/sir_tommy.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (48-card Stock).
- **Search Profile:** Suit-independent building on both Foundations and Tableau keeps the branching factor clean and winnability strong.

---

## 5. References

- `[PySolFC]` — *Assembly* rules (`pysolfc.sourceforge.io/doc/rules/assembly.html`).
- `[WolterSolitaire]` — Politaire *Assembly* listing (`politaire.com/help/assembly`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).
