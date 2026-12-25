---
id: "aces_up"
name: "Aces Up"
aka: ["Idiot's Delight", "Firing Squad", "Aces High", "Drivel"]
family: "Aces Up"
ancestor: null
decks: 1
info_type: "half_open"
mechanic: "clearing"
status: "documented"
eatscript: "../../../games/aces_up.eats"
video: null
---

# Aces Up

> **One-line summary:** Lightning-fast classic — deal 4 cards at a time onto 4 piles, discard any top card outranked by another same-suit top card (Aces high), and finish with only the 4 Aces standing.

| Field | Value |
| :--- | :--- |
| **Game ID** | `aces_up` |
| **Family** | Aces Up |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open (48-card Stock dealt 4 at a time) |
| **Status** | `documented` · `implemented` |
| **Eatscript Source** | [games/aces_up.eats](../../../games/aces_up.eats#L105-L152) |
| **Play Online** | [Play Aces Up](https://solitaireengine.org/?game=aces_up) |

---

## 1. History & Lineage

- **Origin:** One of the most widely played quick patiences of the 20th century, documented in `[MoreheadMottSmith1949]` and `[Parlett1979]` under *Idiot's Delight* and *Aces Up*.

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Deal:** 4 face-up cards onto 4 tableau piles; remaining 48 cards in Stock (12 deals of 4, **0 redeals**).
- **Discarding (Aces High):** Click any pile's top card to discard it if **another pile's top card has the same suit and a higher rank** (Ace is highest, beating King).
- **Empty Piles:** Move **any** pile's top card into an empty pile to uncover buried cards beneath.
- **Victory:** Stock is empty and **only the 4 Aces** remain on the 4 piles.

---

## 3. Solver Considerations

- Despite its lighthearted nickname *Idiot's Delight*, choosing *which* card to shift into an empty pile makes a huge difference — optimal play wins roughly **~10–12%** of deals (vs. ~2% with careless play) `[WolterSolitaire]`, `[GoodsolPGS]`. Keep Aces parked in their own dedicated piles when possible so they never trap lower cards beneath them.

---

## 4. References
- `[MoreheadMottSmith1949]`, `[Parlett1979]`, `[WolterSolitaire]`, `[GoodsolPGS]`, `[PySolFC]`.
