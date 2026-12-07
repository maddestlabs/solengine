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

---

## Shared Family Architecture

In [games/canfield.eats](../../../games/canfield.eats), both variants share `canfield_eval()`, `canfield_on_deal()`, `canfield_can_pick()`, `canfield_can_drop(alt_color, ...)`, `canfield_stock(draw_count, allow_redeal)`, `canfield_on_turn_end()` (auto-filling empty tableau spaces from Reserve zone `6`), and `canfield_status()`.
