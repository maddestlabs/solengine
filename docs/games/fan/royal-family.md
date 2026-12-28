---
id: "royal_family"
name: "Royal Family"
aka: []
family: "Cruel"
ancestor: "cruel"
decks: 1
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/fan.eats"
---

# Royal Family

> **One-line summary:** Inverted Cruel: 4 pre-placed Kings build DOWN in suit to Ace; 12 open four-card fans build up or down in alternating colors with 2 ordered redeals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `royal_family` |
| **Family** | [Fan](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Open (perfect information) |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/fan.eats](../../../games/fan.eats) |
| **Play Online** | [Play Royal Family](https://solitaireengine.org/?game=royal_family) |

---

## 1. History & Lineage

- **Lineage:** King-downward inversion of [Cruel](./cruel.md) with bidirectional alternating-color fans and 2 ordered redeals, documented across `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck, all dealt **face-up**.
- **Foundations:** All 4 Kings are pre-placed on the 4 Foundations.
- **Tableau:** Remaining 48 cards are dealt open into **12 fans of 4 cards each**.

### Play Mechanics
- **Foundations:** Build **DOWN in suit** from the pre-placed Kings to Aces (`K → Q → ... → A`).
- **Tableau Building:** Build **up or down in alternating colors**, one card at a time; **any** single card may fill an empty fan.
- **Redeals:** Up to **2 ordered redeals** in packets of 4.

### Win & Loss Conditions
- **Victory:** All 52 cards built onto the 4 Foundations (K→A in suit).
- **Loss / Deadlock:** No legal moves remain after 2 redeals.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Ordered Redeal | Up to 2 unshuffled gather & re-deals in 4s |
| `2..5` | Foundations | 4 pre-placed Kings; build DOWN in suit K→A |
| `6..17` | Tableau Fans | 12 open fans of 4 |

### Callbacks & Shared Helpers
- `royf_deal`, `royf_drop` alongside `atg_eval`, `atg_pick`, `indf_redeal`, and `cruel_status` in [games/fan.eats](../../../games/fan.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Open (perfect information).
- **Search Profile:** Bidirectional alternating-color building plus unrestricted empty fans make Royal Family highly solvable.

---

## 5. References

- `[PySolFC]` — *Royal Family* rules (`pysolfc.sourceforge.io/doc/rules/royalfamily.html`).
- `[WolterSolitaire]` — Politaire *Royal Family* listing (`politaire.com/help/royalfamily`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).
