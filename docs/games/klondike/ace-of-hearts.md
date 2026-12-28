---
id: "ace_of_hearts"
name: "Ace of Hearts"
aka: []
family: "Klondike"
ancestor: "klondike_draw_1"
decks: 1
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/klondike.eats"
---

# Ace of Hearts

> **One-line summary:** Single-foundation classic by Thomas Warfield where all 52 cards wrap onto one Foundation starting with the Ace of Hearts, supported by 7 open same-suit Yukon-move columns and row-deal Stock.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `ace_of_hearts` |
| **Family** | [Klondike](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `implemented` |
| **Seed Status** | `verified` |
| **Eatscript Source** | [games/klondike.eats](../../../games/klondike.eats) |
| **Play Online** | [Play Ace of Hearts](https://solitaireengine.org/?game=ace_of_hearts) |

---

## 1. History & Lineage

- **Inventor:** Thomas Warfield (created for *Pretty Good Solitaire*) `[GoodsolPGS]`.
- **Lineage:** Unique single-foundation hybrid combining a 1–7 open triangle, Yukon-style group moves, and row-deal Stock, documented across `[GoodsolPGS]`, `[PySolFC]`, and `[WolterSolitaire]`.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Decks:** 1 standard 52-card deck (52 cards).
- **Tableau:** 7 open columns dealt in a triangle (`[1..7]` = 28 cards, all face-up).
- **Stock:** Remaining 24 cards face-down.
- **Foundation:** 1 empty foundation pile.

### Play Mechanics
- **Single Foundation:** Must start specifically with the **Ace of Hearts (`A♥`)**; builds **up regardless of suit**, wrapping continuously from King back to Ace until all 52 cards are stacked onto it.
- **Tableau Building:** Build down in **same suit**. Any face-up card (together with all cards atop it, Yukon-style) may be moved as a unit. **Kings only** (or King-led stacks) fill empty columns.
- **Stock:** Clicking the Stock deals 1 face-up card onto each of the 7 tableau columns (no redeals).

### Win & Loss Conditions
- **Victory:** All 52 cards built onto the single Foundation.
- **Loss / Deadlock:** Stock exhausted and no legal moves remain.

---

## 3. Eatscript Implementation Mapping

### Zone Map
| Zone Index | Role | Notes |
| :---: | :--- | :--- |
| `0` | Stock | 24 cards; deals 1 card to each of 7 columns |
| `2` | Foundation | 1 pile; starts on `A♥`, wraps K→A any suit to 52 |
| `3..9` | Tableau | 1–7 open triangle; down same-suit, Yukon moves, Kings empty |

### Callbacks & Shared Helpers
- `aoh_eval`, `aoh_pick`, `aoh_drop`, `aoh_stock`, and `aoh_status` in [games/klondike.eats](../../../games/klondike.eats).

---

## 4. Solver Considerations

- **Information Visibility:** Half-open (28 open tableau cards + 24 hidden Stock cards).
- **Search Profile:** Unburying the Ace of Hearts first is mandatory before any card can reach the Foundation.

---

## 5. References

- `[GoodsolPGS]` — *Pretty Good Solitaire* game index (`goodsol.com`).
- `[PySolFC]` — *Ace of Hearts* rules (`pysolfc.sourceforge.io/doc/rules/aceofhearts.html`).
- `[WolterSolitaire]` — Politaire *Ace of Hearts* listing (`politaire.com/help/aceofhearts`).
