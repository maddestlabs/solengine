---
id: "indefatigable"
name: "Indefatigable"
aka: []
family: "Fan"
ancestor: "cruel"
decks: 1
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/fan.eats"
---

# Indefatigable

> **One-line summary:** 12 open four-card fans with 4 pre-placed Aces, up-or-down same-suit building, any card to empty fans, and 2 ordered redeals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `indefatigable` |
| **Family** | [Fan](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open (perfect information) |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/fan.eats](../../../games/fan.eats) |
| **Play Online** | [Play Indefatigable](https://solitaireengine.org/?game=indefatigable) |

---

## 1. History & Lineage

- **Lineage:** Forgiving 12-fan patience combining the 4-Ace pre-placement and ordered redeal of [Cruel](./cruel.md) with bidirectional same-suit building and unrestricted empty fans, documented in `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck, all cards dealt **face-up**.
- **Foundations:** All 4 Aces are pre-placed on the 4 Foundations.
- **Tableau:** Remaining 48 cards are dealt open into **12 fans of 4 cards each**.

### Play Mechanics
- **Tableau Building:** Build **up or down in same suit**, one card at a time. **Any** single card may fill an empty fan.
- **Redeals:** Up to **2 ordered redeals** allowed — gather all remaining fans in order without shuffling and re-deal in packets of 4.
- **Foundations:** Build up in suit from the pre-placed Aces to Kings.

### Win & Loss Conditions
- **Victory:** All 52 cards built onto the 4 Foundations (A→K in suit).
- **Loss / Deadlock:** No legal moves remain after 2 redeals.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Ordered Redeal | Up to 2 unshuffled gather & re-deals in 4s |
| `2..5` | Foundations | 4 pre-placed Aces; build up in suit to King |
| `6..17` | Tableau Fans | 12 open fans of 4 |

### Callbacks & Shared Helpers
- `indf_drop`, `indf_redeal` alongside `atg_deal`, `atg_eval`, `atg_pick`, `cruel_status` in [games/fan.eats](../../../games/fan.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Open (perfect information).
- **Search Profile:** Bidirectional same-suit building plus any-card empty fills make most deals readily solvable even before needing a redeal.

---

## 5. References

- `[PySolFC]` — *Indefatigable* rules (`pysolfc.sourceforge.io/doc/rules/indefatigable.html`).
- `[WolterSolitaire]` — Politaire *Indefatigable* listing (`politaire.com/help/indefatigable`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).
