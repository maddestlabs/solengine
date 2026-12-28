# Simple Pairs Family

The **Simple Pairs family** clears cards in **equal-rank pairs** (`A+A`, `2+2`, ..., `K+K`) across varied grid and column layouts — from brisk casual grids to spatial adjacency puzzles like *Monte Carlo* and pure-skill open puzzles like *Nestor* `[Cadogan1870]`, `[MoreheadMottSmith1949]`, `[Parlett1979]`.

- **Eatscript Source:** [games/simple_pairs.eats](../../../games/simple_pairs.eats)
- **Parent Index:** [Game Library](../README.md)

---

## Variant Comparison

| Variant | ID | Layout | Adjacency Rule | Information Model | Status | Doc | Play |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- | :---: |
| **Simple Pairs** | `simple_pairs` | 3 × 3 grid | Any two cards | Half-Open | `documented` · `implemented` | [simple-pairs.md](simple-pairs.md) | [Play](https://solitaireengine.org/?game=simple_pairs) |
| **Monte Carlo** | `monte_carlo` | 5 × 5 grid | Adjacent (8-way) | Half-Open | `documented` · `implemented` | [monte-carlo.md](monte-carlo.md) | [Play](https://solitaireengine.org/?game=monte_carlo) |
| **Nestor** | `nestor` | 8 × 6 + 4 Reserve | Any exposed top | Open | `documented` · `implemented` | [nestor.md](nestor.md) | [Play](https://solitaireengine.org/?game=nestor) |
| **Doublets** | `doublets` | 12 × 4 + 4 Stock | Any exposed top | Half-Open | `documented` · `implemented` | [doublets.md](doublets.md) | [Play](https://solitaireengine.org/?game=doublets) |
| **Decade** | `decade` | 1–52 line + Stock | Contiguous sum 10/20/30 | Half-Open | `documented` · `implemented` | [decade.md](decade.md) | [Play](https://solitaireengine.org/?game=decade) |
| **Twenty** | `twenty` | 20 piles + 8 Foundations (2 decks) | Ace-up / King-down | Half-Open | `documented` · `implemented` | [twenty.md](twenty.md) | [Play](https://solitaireengine.org/?game=twenty) |
| **Vertical** | `vertical` | 7 × 6 + 10 Reserve | Any exposed top | Open | `documented` · `implemented` | [vertical.md](vertical.md) | [Play](https://solitaireengine.org/?game=vertical) |
| **Aces Square** *(Miner Solitaire)* | `aces_square` | 1 | 4×4 grid, pair same-suit in row/col | `documented` · `placeholder` | [aces-square.md](aces-square.md) | [Play](https://solitaireengine.org/?game=aces_square) |
| **Seven Up** | `seven_up` | 1 | 52-card line | 7s & 2–4 card spans summing to 7k | 0 | `documented` · `implemented` | [seven-up.md](seven-up.md) | [Play](https://solitaireengine.org/?game=seven_up) |
| **Simplex** | `simplex` | 1 | 9×1 tableau | Stack same rank (4-of-a-kind clears) | 0 | `documented` · `implemented` | [simplex.md](simplex.md) | [Play](https://solitaireengine.org/?game=simplex) |
| **Triple Alliance** | `triple_alliance` | 1 | 18 fans + 3 cells | 3 consecutive wrapping ranks | 0 | `documented` · `implemented` | [triple-alliance.md](triple-alliance.md) | [Play](https://solitaireengine.org/?game=triple_alliance) |
| **The Lucky Number** | `the_lucky_number` | 2 | 12×4 + 3 JQK cells | Sum-11 pairs & J-Q-K triples | 0 | `documented` · `implemented` | [the-lucky-number.md](the-lucky-number.md) | [Play](https://solitaireengine.org/?game=the_lucky_number) |
| **Neptune** | `neptune` | 8 × 1 auto-refill grid | Consecutive ranks (A-2..Q-K, no wrap) | Half-Open | `documented` · `implemented` | [neptune.md](neptune.md) | [Play](https://solitaireengine.org/?game=neptune) |
| **The Wish** | `the_wish` | 8 × 4 Piquet grid (32 cards) | Equal rank | Open | `documented` · `implemented` | [the-wish.md](the-wish.md) | [Play](https://solitaireengine.org/?game=the_wish) |
| **Isabel** *(Patient Pairs)* | `isabel` | 13 × 4 open grid (52 cards) | Equal rank | Open | `documented` · `implemented` | [isabel.md](isabel.md) | [Play](https://solitaireengine.org/?game=isabel) |
- [Double Nestor](./double-nestor.md) — Two-deck Nestor with 10 open columns of 10 cards and 4 Reserve cards.
- [Foursome](./foursome.md) — Quartets-family clearing game on 6 ±1 columns with 4 single-card Reserves.
- [Right and Left](./right-and-left.md) — Two-deck pairing game with Left and Right Waste piles and unlimited redeals.
