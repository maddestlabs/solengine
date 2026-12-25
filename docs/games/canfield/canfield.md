---
id: "canfield"
name: "Canfield"
aka: ["Demon", "Fascination", "Thirteen"]
family: "Canfield"
ancestor: null
decks: 1
info_type: "half_open"
mechanic: "building"
status: "documented"
eatscript: "../../../games/canfield.eats"
video: null
---

# Canfield

> **One-line summary:** The legendary 1890s Saratoga casino solitaire — a 13-card Reserve, random wrapping Foundation base rank, Draw 3 stock, and 4 auto-refilling tableau columns.

| Field | Value |
| :--- | :--- |
| **Game ID** | `canfield` |
| **Family** | [Canfield Family](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open (12 hidden Reserve cards + 34 Stock cards) |
| **Status** | `documented` · `implemented` |
| **Eatscript Source** | [games/canfield.eats](../../../games/canfield.eats#L185-L234) |
| **Play Online** | [Play Canfield](https://solitaireengine.org/?game=canfield) |

---

## 1. History & Lineage

- **The Saratoga Casino Origin (1890s):** Popularized at **Richard A. Canfield's** famous gambling club in Saratoga Springs, New York, where patrons paid **\$52** for a deck and received **\$5** back for every card placed on the Foundations — giving the house a substantial mathematical edge `[MoreheadMottSmith1949]`, `[Parlett1979]`.
- **The Transatlantic Naming Swap:** In Britain, this 13-card reserve game was known as **Demon** (while *Klondike* was called *Canfield* in many British books). Early American editions like `[Hoyle1907]` even titled the 13-card game *Klondike* before `[USPC1913]` stabilized modern American usage: **Canfield** = 13-card Reserve, **Klondike** = 7-column triangle `[KellerSolLab]`.
- **Lineage:** Parent of [Rainbow](rainbow.md) and a wide family of reserve-pile patiences.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- **Deck:** 1 standard 52-card deck.
- **Reserve (1 pile):** 13 cards dealt with only the top card face-up.
- **Foundations (4 piles):** 1 starter card is dealt face-up onto Foundation 1, establishing `BASE_RANK` for all 4 Foundations.
- **Tableau (4 columns):** 1 face-up card dealt to each of the 4 columns.
- **Stock:** Remaining 34 cards face-down.

### Play Mechanics
- **Foundations:** Start on `BASE_RANK` and build **up in suit**, wrapping King → Ace until each pile has 13 cards.
- **Tableau:** Build **down in alternating colors**, wrapping Ace → King.
  - **Whole-column movement:** Tableau columns move only as a **complete column** onto another tableau column (or single top card to a Foundation).
  - **Auto-refill:** Whenever a tableau column becomes empty, the top card of the Reserve **automatically fills it**. Once the Reserve is empty, any card from the Waste or another Tableau column may fill an empty column.
- **Stock / Waste:** Click Stock to turn **3 cards** face-up onto the Waste (top card playable). **Unlimited redeals** without shuffling.

### Win & Loss Conditions
- **Victory:** All 52 cards reach the 4 Foundations.
- **Loss / Deadlock:** No productive moves remain.

---

## 3. Eatscript Implementation Mapping

Defined in [games/canfield.eats](../../../games/canfield.eats#L10-L135) and [L185-L234](../../../games/canfield.eats#L185-L234).

### Zone Map
| Zone Index | Role | Count | Initial State |
| :---: | :--- | :---: | :--- |
| `0` | Stock | 1 | 34 face-down cards |
| `1` | Waste | 1 | Empty |
| `2..5` | Foundations | 4 | 1 starter card on Zone `2` (`BASE_RANK`) |
| `6` | Reserve | 1 | 13 cards (top face-up) |
| `7..10` | Tableau Columns | 4 | 1 face-up card each |

### Callbacks
- `canfield_on_deal`, `canfield_can_pick`, `canfield_drop_alt`, `canfield_stock_3`, `canfield_on_turn_end`, `canfield_status`, `canfield_eval`.

---

## 4. Solver Considerations

- **Solvability:** Under Draw-3 rules with unlimited redeals, Canfield is notoriously tough — thoughtful (omniscient) solvability is ~70%, while blind/human win rates are typically **~15–35%** `[WolterSolitaire]`, `[BlakeGent2019]`.
- **Key Strategy:** Emptying the **13-card Reserve** is paramount (reflected in `canfield_eval()` penalizing `-30` per remaining Reserve card) because freeing Reserve cards unlocks empty tableau workspaces.

---

## 5. References
- `[Hoyle1907]`, `[USPC1913]`, `[MoreheadMottSmith1949]`, `[Parlett1979]`, `[KellerSolLab]`, `[WolterSolitaire]`, `[BlakeGent2019]`.
