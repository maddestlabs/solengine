---
id: "signora"
name: "Signora"
aka: []
family: "Terrace"
ancestor: "terrace"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/terrace.eats"
---

# Signora

> **One-line summary:** Two-deck Terrace with all 9 tableau columns dealt a starter card, an 11-card Terrace reserve, and wrapping alternating-color Foundations.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `signora` |
| **Family** | [Terrace](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/terrace.eats](../../../games/terrace.eats) |
| **Play Online** | [Play Signora](https://solitaireengine.org/?game=signora) |

---

## 1. History & Lineage

- **Lineage:** Generous two-deck variant of [Terrace](./terrace.md) that deals one initial card to all 9 tableau columns (rather than starting with 4), documented in `[GoodsolPGS]`, `[PySolFC]`, and `[WolterSolitaire]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 2 standard 52-card decks (104 cards).
- **Foundations:** 8 piles; the first card dealt sets the **base rank** for all 8 Foundations.
- **Terrace Reserve:** 11 cards dealt face-up into a single reserve pile (only the top card is playable, directly to Foundations).
- **Tableau:** 9 columns, each dealt 1 face-up card.
- **Stock:** Remaining 83 cards face-down.

### Play Mechanics
- **Foundations:** Build UP in **alternating colors**, wrapping King to Ace, starting from the base rank.
- **Tableau:** Build down in **alternating colors**, wrapping Ace to King, one card at a time. Empty columns automatically refill from Waste (or Stock if Waste is empty).
- **Stock & Waste:** Draw 1 card at a time to Waste; no redeals.

### Win & Loss Conditions
- **Victory:** All 104 cards built onto the 8 Foundations.
- **Loss / Deadlock:** Stock exhausted and no legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 83 cards; Draw 1, 0 redeals |
| `1` | Waste | Top card playable |
| `2..9` | Foundations | Dynamic base rank; up alternating colors wrapping K→A |
| `10..18` | Tableau | 9 columns (1 card each; auto-refill from Waste/Stock) |
| `19` | Terrace Reserve | 11-card reserve; top card plays to Foundations only |

### Callbacks & Shared Helpers
- `sig_deal`, `sig_eval`, `sig_pick`, `sig_drop`, `sig_te` delegating to `t2_*` helpers in [games/terrace.eats](../../../games/terrace.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (83-card hidden Stock).
- **Search Profile:** Starting with all 9 columns active gives broad early staging capacity, keeping win rates high even with 0 redeals.

---

## 5. References

- `[GoodsolPGS]` — *Signora* rules (`goodsol.com/games/signora.html`).
- `[PySolFC]` — *Signora* rules (`pysolfc.sourceforge.io/doc/rules/signora.html`).
- `[WolterSolitaire]` — Politaire *Signora* listing (`politaire.com/help/signora`).
