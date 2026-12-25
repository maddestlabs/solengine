---
id: "chinese_klondike"
name: "Chinese Klondike"
aka: []
family: "Klondike"
ancestor: "klondike_draw_1"
decks: 3
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/klondike.eats"
---

# Chinese Klondike

> **One-line summary:** Three-deck, three-suit Klondike (117 cards — Clubs removed) across a 12-column triangle and 9 Foundations with Draw-1 unlimited redeals.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `chinese_klondike` |
| **Family** | [Klondike](./README.md) |
| **Decks** | 3 decks, 3 suits (117 cards — Clubs omitted) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/klondike.eats](../../../games/klondike.eats) |
| **Play Online** | [Play Chinese Klondike](https://solitaireengine.org/?game=chinese_klondike) |

---

## 1. History & Lineage

- **Lineage:** Three-suit, 117-card expansion of [Klondike](./klondike.md) parallel to [Chinese Spider](../spider/chinese-spider.md), documented in `[PySolFC]`, `[WolterSolitaire]`, and `[GoodsolPGS]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 3 decks with all Clubs removed — 3 copies each of Spades, Hearts, and Diamonds (`3 × 3 × 13 = 117` cards).
- **Tableau:** 12 columns dealt in a triangle (`[1..12]` = 78 cards), only top cards face-up.
- **Stock:** Remaining 39 cards face-down.
- **Foundations:** 9 empty piles built up in suit from Ace to King.

### Play Mechanics
- **Tableau Building:** Build down in **alternating colors** (with 2 red suits and 1 black suit, Spades are the sole black suit); ordered runs move together; Kings only fill empty columns.
- **Stock & Waste:** Draw 1 card at a time to Waste with unlimited redeals.
- **Foundations:** Build up in suit from Ace to King.

### Win & Loss Conditions
- **Victory:** All 117 cards built onto the 9 Foundations (A→K in suit).
- **Loss / Deadlock:** No legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 39 cards; Draw 1, unlimited redeals |
| `1` | Waste | Top card playable |
| `2..10` | Foundations | 9 piles (3♠, 3♥, 3♦), build up A→K |
| `11..22` | Tableau | 12-column triangle (`[1..12]`) |

### Callbacks & Shared Helpers
- `chk_eval`, `chk_can_pick`, `chk_can_drop`, `k1_stock`, `chk_te`, and `chk_status` in [games/klondike.eats](../../../games/klondike.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (66 hidden tableau cards + 39 hidden Stock cards).
- **Color Asymmetry:** With two red suits (♥ ♦) and only one black suit (♠), black cards become a strategic bottleneck on the tableau; moving red cards to Foundations early prevents color starvation.

---

## 5. References

- `[PySolFC]` — *Chinese Klondike* rules (`pysolfc.sourceforge.io/doc/rules/chineseklondike.html`).
- `[WolterSolitaire]` — Politaire *Chinese Klondike* listing (`politaire.com/help/chineseklondike`).
- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).
