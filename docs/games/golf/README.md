# Golf Family

The **Golf family** is the iconic **sequential ±1 rank-clearing** lineage: instead of building suit foundations from Ace to King, players clear tableau cards onto a single central Waste/Foundation pile by playing cards **one rank higher or lower** regardless of suit `[MoreheadMottSmith1949]`, `[Parlett1979]`.

- **Eatscript Source:** [games/golf.eats](../../../games/golf.eats)
- **Parent Index:** [Game Library](../README.md)

---

## Family Lineage

```mermaid
flowchart LR
    Golf["Golf (7×5 Columns, No K-A Wrap)"]
    Golf --> TriPeaks["TriPeaks (Robert Hogue 1989, Wrapping)"]
    Golf --> BlackHole["Black Hole (David Parlett 1979, Open 17×3)"]
    Golf --> ClockworkDial["Clockwork Dial (12 Radial Spokes)"]
```

---

## Variant Comparison

| Variant | ID | Layout | Visibility | K↔A Wrap | Stock | Status | Doc | Play |
| :--- | :--- | :--- | :--- | :---: | :---: | :--- | :--- | :---: |
| **Golf** | `golf` | 7 × 5 columns (35 cards) | Open tableau + 16 stock | No | 16 cards | `documented` · `implemented` | [golf.md](golf.md) | [Play](https://solitaireengine.org/?game=golf) |
| **TriPeaks** | `tri_peaks` | 3 overlapping peaks (28 cards) | Half-Open (18 hidden) | Yes | 23 cards | `documented` · `implemented` | [tri-peaks.md](tri-peaks.md) | [Play](https://solitaireengine.org/?game=tri_peaks) |
| **Black Hole** | `black_hole` | 17 fans of 3 (51 cards) | Open (all visible) | Yes | None | `documented` · `implemented` | [black-hole.md](black-hole.md) | [Play](https://solitaireengine.org/?game=black_hole) |
| **Clockwork Dial** | `clockwork_dial` | 12 radial clock spokes | Half-Open | Yes | Center | `documented` | [clockwork-dial.md](clockwork-dial.md) | [Play](https://solitaireengine.org/?game=clockwork_dial) |

| **Putt Putt** *(Hole in One)* | `putt_putt` | 7 × 5 columns (35 cards) | Open tableau + 16 stock | Yes | 16 cards | `documented` · `implemented` | [putt-putt.md](putt-putt.md) | [Play](https://solitaireengine.org/?game=putt_putt) |
| **Pyramid Golf** *(Escalator)* | `pyramid_golf` | 7-row pyramid (28 cards) | Open pyramid + 23 stock | Yes | 23 cards | `documented` · `implemented` | [pyramid-golf.md](pyramid-golf.md) | [Play](https://solitaireengine.org/?game=pyramid_golf) |
| **King's Way** | `kings_way` | 2 | 8 (K + 1D + 4U) | Up/down alt-color wrap | 1 (Ace-banked) | `documented` · `implemented` | [kings-way.md](kings-way.md) | [Play](https://solitaireengine.org/?game=kings_way) |
| **Bobby** | `bobby` | 2 Foundations + Waste/Stock | Half-Open | Yes | 51 cards (2 redeals) | `documented` · `implemented` | [bobby.md](bobby.md) | [Play](https://solitaireengine.org/?game=bobby) |
- [Double Golf](./double-golf.md) — Two-deck Golf with 9 open columns of 7 cards and King dead ends.
- [Double Putt](./double-putt.md) — Two-deck wrapping Golf (K <-> A) with 9 open columns of 7 cards.
- [Sticko](./sticko.md) — David Parlett's 32-card Piquet-deck solitaire.
- [Striptease](./striptease.md) — Six-foundation Queen-skipping Golf / Take Away puzzle.
