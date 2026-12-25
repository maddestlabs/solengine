---
id: "free_table"
name: "Free Table"
aka: ["Sandbox", "Tabletop Sandbox", "Open Table", "Dealer's Table"]
family: "Sandbox"
ancestor: null
decks: 1
info_type: "open"
mechanic: "sandbox"
status: "documented"
eatscript: "../../../games/free_table.eats"
video: null
---

# Free Table

> **One-line summary:** Pure freeform tabletop sandbox — spawn up to 5 decks and Jokers, place cards anywhere on the felt, lift whole stacks, marquee-select, flip, fan, shuffle, rotate, and gather freely.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `free_table` |
| **Family** | Sandbox |
| **Decks** | 1 default (spawn up to 5 decks + Jokers) |
| **Information Model** | Open |
| **Status** | `documented` · `implemented` |
| **Eatscript Source** | [games/free_table.eats](../../../games/free_table.eats#L19) |
| **Play Online** | [Play Free Table](https://solitaireengine.org/?game=free_table) |

---

## 1. History & Lineage

- **Origin:** An original SolEngine utility/sandbox mode (2026) providing an unrestricted virtual tabletop for practicing deals, testing custom solitaire rules, and inspecting procedural decks and themes.

---

## 2. Formal Rules

<GameLayoutDiagram />
- **No Enforced Rules:** Cards may be placed anywhere on the felt without rank, suit, or zone restrictions. There is no automatic win or loss condition.
- **Decks:** Begins with 1 standard 52-card face-down deck; players can spawn up to **5 decks** plus **Jokers**.
- **Interactions:** Hold or right-drag to lift whole stacks, marquee-select groups, double-tap to flip cards, cascade-fan, shuffle, rotate, and gather freely. Undo is enabled (`allow_undo: true`).

---

## 3. Eatscript Implementation Mapping

Defined in [games/free_table.eats](../../../games/free_table.eats#L19) (`layout: "sandbox"`, `tableaus: 1`, `foundations: 0`, `freecells: 0`, `tableau_deal_counts: [52]`, `supports_solver: false`). All manipulation is handled natively by the engine's sandbox interaction controller.

---

## 4. Solver Considerations

- **Seed Status:** `not_applicable` (`supports_solver: false`). Open-ended sandbox with no objective or rule constraints.
