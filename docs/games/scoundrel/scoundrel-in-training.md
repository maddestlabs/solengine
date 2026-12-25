---
id: "scoundrel_in_training"
name: "Scoundrel in Training"
aka: ["Scoundrel Rookie", "52-Card Scoundrel"]
family: "Scoundrel"
ancestor: "scoundrel"
decks: 1
info_type: "half_open"
mechanic: "rpg"
status: "documented"
eatscript: "../../../games/scoundrel.eats"
video: null
---

# Scoundrel in Training

> **One-line summary:** Beginner-friendly 52-card Scoundrel — keeps Red Court cards and Red Aces in the deck as powerful rank 11–14 weapons and healing potions.

| Field | Value |
| :--- | :--- |
| **Game ID** | `scoundrel_in_training` |
| **Family** | [Scoundrel Family](./README.md) |
| **Decks** | 1 (Full 52-card deck) |
| **Information Model** | Half-Open (4-card visible Room + Dungeon Stock) |
| **Status** | `documented` · `implemented` |
| **Eatscript Source** | [games/scoundrel.eats](../../../games/scoundrel.eats#L301-L365) |
| **Play Online** | [Play Scoundrel in Training](https://solitaireengine.org/?game=scoundrel_in_training) |

---

## 1. Overview & Differences from Standard Scoundrel

- **Full 52-Card Deck:** Retains `J, Q, K, A` of Hearts (`♥`) and Diamonds (`♦`) as high-powered **11–14 Weapons and Potions**, making it far more forgiving while teaching the exact same weapon-degradation, potion-per-room, and flee mechanics as classic [Scoundrel](scoundrel.md).
- **Ideal Entry Point:** Great for learning how to manage HP pacing and weapon ladders before tackling the tighter 44-card classic deck.

## Formal Rules

<GameLayoutDiagram />