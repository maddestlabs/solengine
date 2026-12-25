---
id: "junction"
name: "Junction"
aka: []
family: "Forty Thieves"
ancestor: "double_rail"
decks: 4
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/forty_thieves.eats"
---

# Junction

> **One-line summary:** Four-Piquet-pack (128-card, ranks A and 7–K) rail-style patience with 16 Foundations (A–7–8–9–10–J–Q–K) and 7 alternating-color single-card tableau piles.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `junction` |
| **Family** | [Forty Thieves](./README.md) |
| **Decks** | 4 Piquet packs (128 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/forty_thieves.eats](../../../games/forty_thieves.eats) |
| **Play Online** | [Play Junction](https://solitaireengine.org/?game=junction) |

---

## 1. History & Lineage

- **Lineage:** Four-Piquet-pack cousin of [Single Rail](./single-rail.md) and [Double Rail](./double-rail.md), documented across `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 4 Piquet packs (ranks 2–6 stripped = 32 × 4 = 128 cards: `A, 7, 8, 9, 10, J, Q, K`).
- **Tableau:** 7 piles dealt 1 face-up card each.
- **Stock:** Remaining 121 cards face-down.
- **Foundations:** 16 empty suit piles.

### Play Mechanics
- **Foundations:** Build **up in suit** from Ace directly to 7 through King (`A → 7 → 8 → 9 → 10 → J → Q → K`, 8 cards each).
- **Tableau Building:** Build **down in alternating colors** (`K → Q → J → 10 → 9 → 8 → 7 → A`), moving **one card at a time**; any card fills an empty pile.
- **Stock & Waste:** Draw 1 card at a time to Waste; **no redeals**.

### Win & Loss Conditions
- **Victory:** All 128 cards built onto the 16 Foundations.
- **Loss / Deadlock:** Stock exhausted and no legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 121 cards; Draw 1, 0 redeals |
| `1` | Waste | Top card playable |
| `2..17` | Foundations | 16 piles (`A → 7..K` in suit) |
| `18..24` | Tableau | 7 piles (1 each; down alt-color single) |

### Callbacks & Shared Helpers
- `jnc_eval`, `jnc_pick`, `jnc_drop`, `ft_on_stock`, and `jnc_status` with `exclude_ranks: [2, 3, 4, 5, 6]` in [games/forty_thieves.eats](../../../games/forty_thieves.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (121 Stock cards).
- **Search Profile:** Short 8-card foundation chains make progress brisk once Aces and 7s appear.

---

## 5. References

- `[PySolFC]` — *Junction* rules (`pysolfc.sourceforge.io/doc/rules/junction.html`).
- `[WolterSolitaire]` — Politaire *Junction* listing (`politaire.com/help/junction`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).
