# Archway Family

The **Archway** family descends from the 19th-century French two-deck patience *La Châtelaine* (*Lady of the Manor*) and was modernized by David Parlett into an open-information strategic puzzle featuring a signature semi-circular arch of rank-sorted reserve packets over four central columns.

## Lineage

```mermaid
flowchart LR
    lotm["Lady of the Manor (La Châtelaine)"] --> arc["Archway (David Parlett)"]
    arc --> rel["Relaxed Archway"]
```

## Variants Comparison

| Variant | Game ID | Foundations | Tableau | Arch Reserve | Arch Return |
| :--- | :--- | :--- | :--- | :--- | :--- |
| [Archway](./archway.md) | `archway` | 4 Ace-up + 4 King-down by suit (reversing allowed) | 4×12 open; empty holds 1 card | 13 packets (A–K), any card playable | No |
| [Relaxed Archway](./relaxed-archway.md) | `relaxed_archway` | 4 Ace-up + 4 King-down by suit (reversing allowed) | 4×12 open; empty holds 1 card | 13 packets (A–K), any card playable | Yes (tableau top → matching rank) |
| [Lady of the Manor](../lady-of-the-manor/lady-of-the-manor.md) | `lady_of_the_manor` | 8 Ace-up regardless of suit | 4×12 face-down (tops up); no refill | 12 packets (2–K), top card playable | No |

## Shared Architecture
All three games live in [games/archway.eats](../../../games/archway.eats) and share the same 26-zone board (`0..7` foundations, `8..11` central tableau columns, `12..24` semi-circular Arch reserve packets, `25` hidden scratch stock) and custom radial `on_layout` (`arc_layout_common`).
