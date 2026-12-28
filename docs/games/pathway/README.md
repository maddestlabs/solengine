# Pathway Family

The **Pathway** family features open-information expedition solitaires where the player traverses a winding card trail from Start to Destination by managing a small active hand.

## Games in This Family

| Game | ID | Deck | Path Length | Hand Size | Core Mechanic |
| :--- | :--- | :---: | :---: | :---: | :--- |
| [Pathway](./pathway.md) | `pathway` | 1 (54 cards, 2 Jokers) | 12 (S-Path) | 6 | Play equal or higher card (or wild Joker) to cross; swap played card face-down onto path and take crossed card into hand |

## Shared Architecture

Implemented in [games/pathway.eats](../../../games/pathway.eats) using a custom `on_layout` serpentine S-curve (`Z3..Z14`) paired with a 6-slot bottom hand arc (`Z15..Z20`) and atomic card-swap transactions via `on_drop` and `on_card_click`.
