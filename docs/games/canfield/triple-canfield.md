---
id: "triple_canfield"
name: "Triple Canfield"
aka: []
family: "Canfield"
ancestor: "canfield"
decks: 3
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/canfield.eats"
---

# Triple Canfield

> **One-line summary:** Three-deck Canfield with 12 wrapping suit Foundations, a 26-card auto-refilling Reserve, 7 alternating-color tableau columns, and Draw-3 Stock with unlimited redeals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `triple_canfield` |
| **Family** | [Canfield](./README.md) |
| **Decks** | 3 (156 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/canfield.eats](../../../games/canfield.eats) |
| **Play Online** | [Play Triple Canfield](https://solitaireengine.org/?game=triple_canfield) |

---

## 1. History & Lineage

- **Inventor:** Thomas Warfield (created for *Pretty Good Solitaire*) `[GoodsolPGS]`.
- **Lineage:** Three-deck expansion of [Canfield](./canfield.md) and [Double Canfield](./double-canfield.md), documented across `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 3 standard 52-card decks (156 cards).
- **Foundations:** 12 piles; 1 starter card is dealt to Foundation 1 to set the wrapping **base rank**.
- **Reserve:** 26 cards (top face-up, auto-refills empty tableau columns).
- **Tableau:** 7 columns of 1 face-up card each.
- **Stock:** Remaining 122 cards face-down.

### Play Mechanics
- **Foundations:** Build up in suit from the dealt base rank, **wrapping K→A** (13 cards each).
- **Tableau Building:** Build down in **alternating colors** (wrapping A→K); ordered runs move together; empty spaces auto-refill from Reserve (and accept any card/run once Reserve clears).
- **Stock & Waste:** Draw 3 cards at a time to Waste with **unlimited redeals**.

### Win & Loss Conditions
- **Victory:** All 156 cards built onto the 12 Foundations.
- **Loss / Deadlock:** No productive moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0..1` | Stock & Waste | 122 cards; Draw 3, unlimited redeals |
| `2..13` | Foundations | 12 piles; wrap K→A in suit from `BASE_RANK` |
| `14` | Reserve | 26 cards; auto-refills empty tableau |
| `15..21` | Tableau | 7 columns (alt-color wrap) |

### Callbacks & Shared Helpers
- `tcf_*` delegating to shared `mcf_*` helpers in [games/canfield.eats](../../../games/canfield.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (25 hidden Reserve cards + 122 Stock cards).
- **Search Profile:** Seven tableau columns give strong working space for exhausting the 26-card Reserve.

---

## 5. References

- `[PySolFC]` — *Triple Canfield* rules (`pysolfc.sourceforge.io/doc/rules/triplecanfield.html`).
- `[WolterSolitaire]` — Politaire *Triple Canfield* listing (`politaire.com/help/triplecanfield`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).
