---
id: "unusual"
name: "Unusual"
aka: []
family: "Cruel"
ancestor: "cruel"
decks: 2
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/fan.eats"
---

# Unusual

> **One-line summary:** Two-deck Cruel: 8 pre-placed Aces, 24 open fans of 4 building down in suit, empty spaces stay empty, unlimited unshuffled redeals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `unusual` |
| **Family** | [Fan](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Open (perfect information) |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/fan.eats](../../../games/fan.eats) |
| **Play Online** | [Play Unusual](https://solitaireengine.org/?game=unusual) |

---

## 1. History & Lineage

- **Lineage:** Direct two-deck expansion of [Cruel](./cruel.md) across 24 four-card fans, documented across `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 2 standard 52-card decks (104 cards), all dealt **face-up**.
- **Foundations:** All 8 Aces are pre-placed on the 8 Foundations.
- **Tableau:** Remaining 96 cards are dealt open into **24 fans of 4 cards each**.

### Play Mechanics
- **Tableau Building:** Build down in **same suit**, one card at a time. Empty spaces **cannot** be filled until the next redeal.
- **Ordered Redeal:** Unlimited unshuffled redeals — gather remaining fans in order and re-deal in packets of 4 whenever at least one move has changed the fan sizes.
- **Foundations:** Build up in suit from the pre-placed Aces to Kings.

### Win & Loss Conditions
- **Victory:** All 104 cards built onto the 8 Foundations (A→K in suit).
- **Loss / Deadlock:** No legal moves remain and redealing no longer alters the fans.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Ordered Redeal | Unlimited unshuffled gather & re-deal in 4s |
| `2..9` | Foundations | 8 pre-placed Aces; build up in suit to King |
| `10..33` | Tableau Fans | 24 open fans of 4 |

### Callbacks & Shared Helpers
- `unu_deal`, `unu_would_change`, `unu_eval`, `unu_pick`, `unu_drop`, `unu_redeal`, and `unu_status` in [games/fan.eats](../../../games/fan.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Open (perfect information).
- **Search Profile:** Deterministic ordered redeals across 24 fans give wide visibility and frequent early foundation progress.

---

## 5. References

- `[PySolFC]` — *Unusual* rules (`pysolfc.sourceforge.io/doc/rules/unusual.html`).
- `[WolterSolitaire]` — Politaire *Unusual* listing (`politaire.com/help/unusual`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).
