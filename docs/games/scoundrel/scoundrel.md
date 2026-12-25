---
id: "scoundrel"
name: "Scoundrel"
aka: ["Scoundrel Dungeon Solitaire"]
family: "Scoundrel"
ancestor: null
decks: 1
info_type: "half_open"
mechanic: "rpg"
status: "documented"
eatscript: "../../../games/scoundrel.eats"
video: null
---

# Scoundrel

> **One-line summary:** Zach Gage & Kurt Bieg's 2011 roguelike card-dungeon classic — survive a 44-card deck of Spades/Clubs monsters, Diamond weapons, and Heart potions across 4-card dungeon rooms.

| Field | Value |
| :--- | :--- |
| **Game ID** | `scoundrel` |
| **Family** | [Scoundrel Family](./README.md) |
| **Decks** | 1 (44 cards — Red Face Cards & Red Aces removed) |
| **Information Model** | Half-Open (4-card visible Room + Dungeon Stock) |
| **Status** | `documented` · `implemented` |
| **Eatscript Source** | [games/scoundrel.eats](../../../games/scoundrel.eats#L234-L299) |
| **Play Online** | [Play Scoundrel](https://solitaireengine.org/?game=scoundrel) |

---

## 1. History & Lineage

- **Invention (2011):** Created by indie game designers **Zach Gage** and **Kurt Bieg** in 2011 as a minimalist tabletop roguelike playable with a single standard deck of cards. It sparked a modern wave of "solitaire dungeon crawlers" and showcases SolEngine's custom Eatscript HUD widget API (`set_board_card`, `add_card_bar`, `add_card_button`).

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deck
- **Deck (44 cards):** Remove all **Red Face Cards (`J, Q, K` of ♥/♦)** and **Red Aces (`A♥`, `A♦`)**. Aces of Spades/Clubs have value **14**.
- **Starting Health:** **20 HP** (maximum 20 HP).
- **Dungeon Room:** 4 cards dealt face-up from the Dungeon Stock.

### Card Roles
- **♠ Spades & ♣ Clubs (Monsters):** Deal damage equal to their rank (`2–14`).
  - **Barehanded:** Take full monster damage.
  - **With Weapon:** Take `max(0, monster_rank - weapon_rank)` damage, and stack the slain monster onto your weapon. **Weapon Degradation:** Once a weapon kills a monster of rank `R`, that weapon may only be used against future monsters of **strictly lower rank (`< R`)**.
- **♦ Diamonds (Weapons):** Equip immediately (replacing any previous weapon and resetting its degradation cap).
- **♥ Hearts (Potions):** Heal HP equal to rank (capped at 20). **Only 1 potion may heal you per room** — a second potion in the same room is discarded with no effect.

### Room Flow & Fleeing
- Resolve **3 of the 4 cards** in the current room; the 4th card carries over into the next room as 3 fresh cards are dealt.
- **Avoid Room (Flee):** Before resolving any card in a fresh room, you may **Flee** — putting all 4 room cards on the bottom of the Dungeon deck — **never twice in a row**.

### Win & Loss Conditions
- **Victory:** Survive with `> 0 HP` until the Dungeon deck and room are cleared.
- **Defeat:** Health drops to `0 HP` or below.

---

## 3. Solver Considerations

- **Key Strategy:** Treat your weapon's degradation ladder carefully — slaying a low-rank `4♠` with a `10♦` weapon ruins the weapon for every future monster `4..14`! Often it is smarter to absorb a small 2–4 HP hit barehanded to preserve a fresh weapon for high-rank Jacks, Queens, Kings, and Aces.
