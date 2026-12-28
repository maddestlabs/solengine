---
id: "ripple_fan"
name: "Ripple Fan"
aka: []
family: "Cruel"
ancestor: "cruel"
decks: 1
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/fan.eats"
---

# Ripple Fan

> **One-line summary:** Cruel with all four Aces shuffled into 13 four-card fans, building down in suit with unlimited unshuffled redeals in packets of four.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `ripple_fan` |
| **Family** | [Fan](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open (perfect information) |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/fan.eats](../../../games/fan.eats) |
| **Play Online** | [Play Ripple Fan](https://solitaireengine.org/?game=ripple_fan) |

---

## 1. History & Lineage

- **Lineage:** Direct variant of [Cruel](./cruel.md) that leaves all four Aces shuffled inside the deck across 13 four-card fans instead of pre-placing them on Foundations, documented in `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck, all 52 cards dealt **face-up**.
- **Tableau:** 13 open fans of 4 cards each (`13 × 4 = 52`).
- **Foundations:** 4 empty piles built up in suit from Ace to King.

### Play Mechanics
- **Tableau Building:** Build down in **same suit**, one card at a time. Empty spaces **cannot** be filled until the next redeal.
- **Ordered Redeal:** At any time after making at least one move that alters fan sizes, click the Redeal zone to gather all remaining tableau fans in order (without shuffling) and re-deal them left-to-right in packets of 4. Unlimited redeals.
- **Foundations:** Move Aces to empty Foundations and build up in suit to King.

### Win & Loss Conditions
- **Victory:** All 52 cards built onto the 4 Foundations (A→K in suit).
- **Loss / Deadlock:** No legal moves remain and redealing no longer changes the fan groupings.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Ordered Redeal | Unlimited unshuffled gather & re-deal in 4s |
| `2..5` | Foundations | Start empty; build up in suit A→K |
| `6..18` | Tableau Fans | 13 open fans of 4 cards |

### Callbacks & Shared Helpers
- `rf_would_change`, `rf_eval`, `rf_pick`, `rf_drop`, `rf_redeal`, and `cruel_status` in [games/fan.eats](../../../games/fan.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Open (perfect information).
- **Search Profile:** Identical deterministic redeal puzzle structure to Cruel, with the added initial step of uncovering the four Aces.

---

## 5. References

- `[PySolFC]` — *Ripple Fan* rules (`pysolfc.sourceforge.io/doc/rules/ripplefan.html`).
- `[WolterSolitaire]` — Politaire *Ripple Fan* listing (`politaire.com/help/ripplefan`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).
