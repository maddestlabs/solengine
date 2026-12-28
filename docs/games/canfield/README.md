# Canfield Family

The **Canfield family** (known in Britain as **Demon**) is defined by its **13-card Reserve**, a **random Foundation starter card** that sets a wrapping base rank (`K → A`), and **4 compact tableau columns** that automatically refill from the Reserve `[Hoyle1907]`, `[USPC1913]`, `[Parlett1979]`.

- **Eatscript Source:** [games/canfield.eats](../../../games/canfield.eats)
- **Parent Index:** [Game Library](../README.md)

---

## Family Lineage

```mermaid
flowchart LR
    Canfield["Canfield / Demon (Saratoga 1890s, Draw 3, Alt-Color)"]
    Canfield --> Rainbow["Rainbow (Draw 1, 0 Redeals, Any-Suit)"]
```

---

## Variant Comparison

| Variant | ID | Tableau Build | Stock Draw | Redeals | Move Group | Status | Doc | Play |
| :--- | :--- | :--- | :---: | :---: | :--- | :--- | :--- | :---: |
| **Canfield** | `canfield` | Alternating color (wrap) | Draw 3 | Unlimited | Whole column | `documented` · `implemented` | [canfield.md](canfield.md) | [Play](https://solitaireengine.org/?game=canfield) |
| **Rainbow** | `rainbow` | Any suit (wrap) | Draw 1 | 0 (1 pass) | Whole column | `documented` · `implemented` | [rainbow.md](rainbow.md) | [Play](https://solitaireengine.org/?game=rainbow) |
| **Superior Canfield** | `superior_canfield` | Alt-color (wrap) | Draw 3 | Unlimited | Whole column | `documented` · `implemented` | [superior-canfield.md](superior-canfield.md) | [Play](https://solitaireengine.org/?game=superior_canfield) |
| **Acme** | `acme` | Same suit | Draw 1 | 1 | Single card | `documented` · `implemented` | [acme.md](acme.md) | [Play](https://solitaireengine.org/?game=acme) |
| **Storehouse** | `storehouse` | Same suit (wrap) | Draw 1 | 2 | Ordered same-suit | `documented` · `implemented` | [storehouse.md](storehouse.md) | [Play](https://solitaireengine.org/?game=storehouse) |
| **Chameleon** | `chameleon` | Any suit (wrap) | Draw 1 | 0 | Ordered | `documented` · `implemented` | [chameleon.md](chameleon.md) | [Play](https://solitaireengine.org/?game=chameleon) |
| **Double Canfield** | `double_canfield` | Alt-color (wrap) | Draw 3 | Unlimited | Whole column | `documented` · `implemented` | [double-canfield.md](double-canfield.md) | [Play](https://solitaireengine.org/?game=double_canfield) |
| **American Toad** | `american_toad` | Same suit (wrap) | Draw 1 | 1 | Ordered same-suit | `documented` · `implemented` | [american-toad.md](american-toad.md) | [Play](https://solitaireengine.org/?game=american_toad) |
| **Eagle Wing** | `eagle_wing` | Same suit (wrap) | Draw 1 | 2 | Ordered same-suit | `documented` · `implemented` | [eagle-wing.md](eagle-wing.md) | [Play](https://solitaireengine.org/?game=eagle_wing) |
| **Duchess** | `duchess` | Alt-color (wrap) | Draw 1 | 1 | Ordered alt-color | `documented` · `implemented` | [duchess.md](duchess.md) | [Play](https://solitaireengine.org/?game=duchess) |
| **Gate** | `gate` | Alt-color | Draw 1 | 0 | Ordered alt-color | `documented` · `implemented` | [gate.md](gate.md) | [Play](https://solitaireengine.org/?game=gate) |
| **Canfield Rush** | `canfield_rush` | Alt-color (wrap) | Draw 3→2→1 | 2 (3 passes) | Whole column | `documented` · `implemented` | [canfield-rush.md](canfield-rush.md) | [Play](https://solitaireengine.org/?game=canfield_rush) |
| **Demons and Thieves** | `demons_and_thieves` | Split: 4 alt-color / 5 same-suit (2d) | Draw 1 | 2 (3 passes) | Ordered runs | `documented` · `implemented` | [demons-and-thieves.md](demons-and-thieves.md) | [Play](https://solitaireengine.org/?game=demons_and_thieves) |
| **Lafayette** | `lafayette` | Alt-color (dual A↑/K↓ Fnd, 7s empty) | Draw 3 | Unlimited | Ordered runs | `documented` · `implemented` | [lafayette.md](lafayette.md) | [Play](https://solitaireengine.org/?game=lafayette) |
| **Triple Canfield** | `triple_canfield` | Alt-color (wrap, 3d, 26 Res, 7 cols) | Draw 3 | Unlimited | Ordered runs | `documented` · `implemented` | [triple-canfield.md](triple-canfield.md) | [Play](https://solitaireengine.org/?game=triple_canfield) |
| **Quadruple Canfield** | `quadruple_canfield` | Alt-color (wrap, 4d, 39 Res, 8 cols) | Draw 3 | Unlimited | Ordered runs | `documented` · `implemented` | [quadruple-canfield.md](quadruple-canfield.md) | [Play](https://solitaireengine.org/?game=quadruple_canfield) |

---

## Shared Family Architecture

In [games/canfield.eats](../../../games/canfield.eats), both variants share `canfield_eval()`, `canfield_on_deal()`, `canfield_can_pick()`, `canfield_can_drop(alt_color, ...)`, `canfield_stock(draw_count, allow_redeal)`, `canfield_on_turn_end()` (auto-filling empty tableau spaces from Reserve zone `6`), and `canfield_status()`.
- [Anno Domini](./anno-domini.md) — Year-encoded wrapping solitaire (2026: base ranks 3, A, 3, 7).
- [Duke](./duke.md) — Straightforward cousin of Duchess with 4 reserves of 3 cards and 2 redeals.
- [Candike](./candike.md) — Canfield with 7 columns of 2 cards (1 down, 1 up) and Draw-3 unlimited Stock.
- [Ladies Battle](./ladies-battle.md) — Queen-to-Jack wrapping patience with 4 Reserve Jacks and 6 auto-refilling columns.
- [Little Gate](./little-gate.md) — Compact 4-rail variant of Gate.
