# Simple Addition Family

The **Simple Addition family** is the classic **grid-based sum-pairing** lineage: cards are dealt into a flat grid (3×3, 5×2, or 12 columns) and cleared in pairs summing to a target total (**10, 11, 13, or 14**) `[Cadogan1870]`, `[MoreheadMottSmith1949]`, `[Parlett1979]`.

- **Eatscript Source:** [games/simple_addition.eats](../../../games/simple_addition.eats)
- **Parent Index:** [Game Library](../README.md)

---

## Variant Comparison

| Variant | ID | Layout | Target Sum | Court / Ten Rule | Status | Doc | Play |
| :--- | :--- | :--- | :---: | :--- | :--- | :--- | :---: |
| **Block Ten** | `block_ten` | 3 × 3 grid (9) | 10 | Court pairs (`J-J`, `Q-Q`, `K-K`); **10s block slots!** | `documented` · `implemented` | [block-ten.md](block-ten.md) | [Play](https://solitaireengine.org/?game=block_ten) |
| **Elevens** | `elevens` | 3 × 3 grid (9) | 11 | Click any `J/Q/K` when all three are present | `documented` · `implemented` | [elevens.md](elevens.md) | [Play](https://solitaireengine.org/?game=elevens) |
| **Thirteens** | `thirteens` | 5 × 2 grid (10) | 13 | Kings clear alone | `documented` · `implemented` | [thirteens.md](thirteens.md) | [Play](https://solitaireengine.org/?game=thirteens) |
| **Fourteens** | `fourteens` | 12 open columns | 14 | All ranks pair (`K+A` .. `7+7`) | `documented` · `implemented` | [fourteens.md](fourteens.md) | [Play](https://solitaireengine.org/?game=fourteens) |

### Newly Added Variants
- **[Baroness](baroness.md)** (`baroness`)
- **[Tens](tens.md)** (`tens`)
- **[Fifteens](fifteens.md)** (`fifteens`)
- **[Eighteens](eighteens.md)** (`eighteens`)
- **[Exit](exit.md)** (`exit`)
