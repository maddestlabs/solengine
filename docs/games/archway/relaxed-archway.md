---
id: "relaxed_archway"
name: "Relaxed Archway"
aka: []
family: "Archway"
ancestor: "archway"
decks: 2
info_type: "open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/archway.eats"
video: null
---

# Relaxed Archway

> **One-line summary:** Forgiving variant of David Parlett's Archway that lets tableau top cards return to their matching rank Arch packet.

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `relaxed_archway` |
| **Family** | [Archway](./README.md) |
| **Decks** | 2 (104 cards) |
| **Information Model** | Open |
| **Status** | `implemented` |
| **Eatscript Source** | [games/archway.eats](../../../games/archway.eats) |
| **Play Online** | [Play Relaxed Archway](https://solitaireengine.org/?game=relaxed_archway) |

---

## 1. History & Lineage

- **Origin:** Modern forgiving variant of David Parlett's [Archway](./archway.md) popularized by digital patience suites (including Ministry of Solitaire) to give players a tactical release valve from strict Archway's `<1%` natural win rate.

---

## 2. Formal Rules

<GameLayoutDiagram />
### Setup & Deal
- Identical to [Archway](./archway.md): 2 decks (104 cards), 4 Ace-up + 4 King-down foundations in two flanking 2×2 blocks, 4 fanned face-up tableau columns of 12, and 13 rank-sorted Arch reserve packets overhead.

### Play Mechanics
- All rules of [Archway](./archway.md) apply (dual suit foundations with reversing, any Arch card playable, single-card empty tableau spaces), **plus one relaxation**:
  - **Return to Arch:** The top card of any tableau column (`8..11`) may be moved **back** into its matching rank Arch packet (`12..24`, even if that Arch packet is currently empty).

### Win & Loss Conditions
- **Victory:** All 104 cards are built onto the 8 foundations.
- **Loss / Deadlock:** No legal moves remain.

---

## 3. Eatscript Implementation Mapping

Shares the exact zone map (`0..25`), `arc_deal`, `arc_layout`, `arc_pick`, and `arc_status` with [Archway](./archway.md) in [games/archway.eats](../../../games/archway.eats), using `arc_relaxed_drop` / `arc_relaxed_on_drop` (`allow_arch_return = True`).

---

## 4. Solver Considerations
- **Seed Status:** `verified` (seed `2026` replay-verified via `solcli`).

## References
- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).
