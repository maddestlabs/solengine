# Fan Family

The **Fan family** is the classic **open, small-pile, same-suit** patience lineage: all 52 cards are dealt face-up into compact 3- or 4-card fans, with strict single-card same-suit building and distinct redeal or empty-space rules `[Cadogan1870]`, `[Dick1883]`, `[Parlett1979]`.

- **Eatscript Source:** [games/fan.eats](../../../games/fan.eats)
- **Parent Index:** [Game Library](../README.md)

---

## Family Lineage

```mermaid
flowchart LR
    LaBelleLucie["La Belle Lucie (18 Fans, 2 Shuffled Redeals, No Empty Fill)"]
    LaBelleLucie --> TheFan["The Fan (18 Fans, 0 Redeals, Kings Fill Empty)"]
    LaBelleLucie --> Cruel["Cruel (12×4 Piles, Pre-Placed Aces, Unlimited Unshuffled Redeals)"]
```

---

## Variant Comparison

| Variant | ID | Fans / Piles | Empty Space | Redeals | Status | Doc | Play |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- | :---: |
| **La Belle Lucie** | `la_belle_lucie` | 17 × 3 + 1 (18 fans) | Cannot be filled | 2 (shuffled) | `documented` · `implemented` | [la-belle-lucie.md](la-belle-lucie.md) | [Play](https://solitaireengine.org/?game=la_belle_lucie) |
| **The Fan** | `the_fan` | 17 × 3 + 1 (18 fans) | Kings only | 0 | `documented` · `implemented` | [the-fan.md](the-fan.md) | [Play](https://solitaireengine.org/?game=the-fan) |
| **Cruel** | `cruel` | 12 × 4 (Aces pre-placed) | Cannot be filled | Unlimited (unshuffled) | `documented` · `implemented` | [cruel.md](cruel.md) | [Play](https://solitaireengine.org/?game=cruel) |

### Newly Added Variants
- **[Bristol](bristol.md)** (`bristol`)
- **[Perseverance](perseverance.md)** (`perseverance`)
- **[Shamrocks](shamrocks.md)** (`shamrocks`)
- **[Super Flower Garden](super-flower-garden.md)** (`super_flower_garden`)
- **[Three Shuffles and a Draw](three-shuffles-and-a-draw.md)** (`three_shuffles_and_a_draw`)
- **[Trefoil](trefoil.md)** (`trefoil`)
- **[House in the Woods](house-in-the-woods.md)** (`house_in_the_woods`)
- **[House on the Hill](house-on-the-hill.md)** (`house_on_the_hill`)
