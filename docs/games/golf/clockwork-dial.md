---
id: "clockwork_dial"
name: "Clockwork Dial"
aka: ["Radial Clock", "Sun Dial", "Watch"]
family: "Golf"
ancestor: "golf"
decks: 1
info_type: "half_open"
mechanic: "clearing"
status: "documented"
eatscript: "../../../games/golf.eats"
video: null
---

# Clockwork Dial

> **One-line summary:** A SolEngine-original radial Golf variant — 12 clock-face spokes fanning outward around a central Foundation and Stock dial.

| Field | Value |
| :--- | :--- |
| **Game ID** | `clockwork_dial` |
| **Family** | [Golf Family](./README.md) |
| **Decks** | 1 (52 cards) |
| **Information Model** | Half-Open |
| **Status** | `documented` |
| **Play Online** | [Play Golf Family](https://solitaireengine.org/?game=black_hole) |

---

## 1. Concept & Design

- **SolEngine Original:** Designed to showcase SolEngine's `radial_clock` layout geometry — arranging 12 tableau spokes of 3 cards (36 cards total) like hours on a brass pocket-watch dial around a central Foundation and 15-card Stock.
- **Mechanics:** Combines [Golf](golf.md)'s stock-backed ±1 sequential clearing with [TriPeaks](tri-peaks.md)'s King↔Ace wrapping and [Black Hole](black-hole.md)'s radial board layout.

---

## 2. Formal Rules

<GameLayoutDiagram />
- **Tableau:** 12 radial spokes of 3 cards each (top card face-up; lower cards reveal as uncovered).
- **Center Foundation:** Starts with 1 face-up card; clear exposed spoke cards **±1 in rank** (wrapping `K ↔ A`, any suit).
- **Center Stock:** Remaining 15 cards; click to deal a fresh card onto the center Foundation (0 redeals).
- **Victory:** Clear all 12 clock spokes onto the center Foundation.

---

## 3. References
- See [Golf](golf.md), [TriPeaks](tri-peaks.md), and [Black Hole](black-hole.md) in the [Golf Family](./README.md).
