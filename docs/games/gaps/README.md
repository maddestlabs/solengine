# Gaps Family

The **Gaps family** arranges the deck face-up in a grid, removes one rank (Aces or Kings) to create empty spaces, and challenges the player to slide cards into gaps to form ascending same-suit sequences `[MoreheadMottSmith1949]`, `[Parlett1979]`.

- **Eatscript Source:** [games/gaps.eats](../../../games/gaps.eats)
- **Parent Index:** [Game Library](../README.md)

---

## Variant Comparison

| Variant | ID | Grid | Removed Rank | Redeals | Status | Doc | Play |
| :--- | :--- | :---: | :---: | :---: | :--- | :--- | :---: |
| **Gaps** *(Montana / Spaces)* | `gaps` | 4 × 13 | Aces (4) | 2 | `documented` · `implemented` | [gaps.md](gaps.md) | [Play](https://solitaireengine.org/?game=gaps) |
| **Addiction** | `addiction` | 4 × 13 | Aces (4) | 3 | `documented` · `implemented` | [addiction.md](addiction.md) | [Play](https://solitaireengine.org/?game=addiction) |
| **Maze** | `maze` | 6 × 9 (cyclic) | Kings (4) | 0 | `documented` · `implemented` | [maze.md](maze.md) | [Play](https://solitaireengine.org/?game=maze) |
| **House of Commons** | `house_of_commons` | 1 (40-card) | 4×10 grid (2–10) | Gaps (1 redeal) | 1 | `documented` · `implemented` | [house-of-commons.md](house-of-commons.md) | [Play](https://solitaireengine.org/?game=house_of_commons) |
- [Free Parking](./free-parking.md) — Bidirectional Montana / Gaps allowing gap fills both left and right.
- [Spaces and Aces](./spaces-and-aces.md) — No-redeal 4×14 Montana with all 4 Aces in play.
