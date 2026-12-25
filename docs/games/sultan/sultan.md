---
id: "sultan"
name: "Sultan"
aka: ["Sultan of Turkey", "Emperor of Germany", "Harem"]
family: "Sultan"
decks: 2
info_type: "half_open"
mechanic: "building"
status: "implemented"
eatscript: "../../../games/sultan.eats"
video: null
---

# Sultan

> **One-line summary:** Two-deck patience: surround the untouched King of Hearts with 8 Queens by building 7 Kings and A♥ up in suit (2 redeals).

| Field | Value |
| :--- | :--- |
| **Game ID(s)** | `sultan` |
| **Family** | Sultan |
| **Decks** | 2 (104 cards) |
| **Eatscript Source** | [games/sultan.eats](../../../games/sultan.eats) |
| **Play Online** | [Play Sultan](https://solitaireengine.org/?game=sultan) |

## Formal Rules

<GameLayoutDiagram />

### Setup & Deal
- **Center 3×3 Throne (Zones `0–8`):** Extract all 8 Kings and one Ace of Hearts from the two shuffled 52-card decks and arrange them in the traditional 3×3 formation:
  - **Top row:** `K♦` (Zone 4) · `A♥` (Zone 8) · `K♦` (Zone 5)
  - **Middle row:** `K♣` (Zone 6) · **`K♥` (Zone 0, The Sultan)** · `K♣` (Zone 7)
  - **Bottom row:** `K♠` (Zone 2) · `K♥` (Zone 1) · `K♠` (Zone 3)
- **Flanking Divan Reserve (Zones `9–16`):** Deal 8 single face-up reserve cards in two vertical columns flanking the 3×3 throne — 4 on the left (Zones `9–12`) and 4 on the right (Zones `13–16`).
- **Stock & Waste (Zones `18` & `17`):** Place the remaining 87 cards face-down in the Stock (bottom center-left) beside the empty Waste pile (bottom center-right).

### Play Mechanics
- **The Sultan (Zone `0`):** Remains untouched in the center throughout the game.
- **8 Outer Foundations (Zones `1–8`):** Build up in suit, wrapping from King to Ace (`K → A → 2 → … → Q`), stopping when each pile reaches its Queen. Because Zone `8` starts with `A♥`, it builds `A♥ → 2♥ → … → Q♥`, while Zone `1` starts with the second `K♥` and builds `K♥ → A♥ → 2♥ → … → Q♥`.
- **Divan Reserve (Zones `9–16`):** Cards in the 8 Divan slots are playable to any matching outer foundation. Whenever a Divan slot becomes empty, it automatically refills from the top of the Waste pile (or from the Stock if the Waste is empty).
- **Stock & Waste (Zones `18` & `17`):** Click Stock to turn 1 card face-up to Waste. The top card of the Waste is playable to any outer foundation. When the Stock is exhausted, you may turn the Waste back over into the Stock up to **2 redeals** (3 passes total).
- **Victory:** All 8 outer foundations show Queens, surrounding the Sultan (`K♥`) in the center (all 104 cards placed).

## Solver Considerations
- **Seed Status:** `verified` (seed `2026` verified via `solcli`).

## References
- `[Parlett1979]` — See [REFERENCES.md](../REFERENCES.md).
