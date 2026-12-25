---
title: Games, Rules & Procedural Layouts
---

# Games, Rules & Procedural Layouts

SolEngine games are defined via `sol.define_game({...})` with scoped rule callbacks, undo-recorded board mutations, optional procedural layout builders, floating HUD cards, and interactive Help sidebar metadata.

👉 Full single-page reference: [Board State](/engine/cheatsheet#game_board) · [Layouts & Dealing](/engine/cheatsheet#game_layout) · [HUD & Series](/engine/cheatsheet#game_hud_series)

---

## Defining a Game (`sol.define_game`)

```python
def dial_on_deal():
    # Optional custom deal / pose overrides
    pass

def dial_can_pick(z, i):
    # Return true if card at (z, i) may be picked up
    return i == zone_size(z) - 1 and card_face_up(z, i)

def dial_can_drop(from_z, i, to_z):
    # Return true if substack starting at (from_z, i) may drop on to_z
    if zone_role(to_z) != "foundation":
        return False
    if zone_size(to_z) == 0:
        return True
    r1 = card_rank(from_z, i)
    r2 = card_rank(to_z, zone_size(to_z) - 1)
    diff = abs(r1 - r2)
    return diff == 1 or diff == 12

def dial_eval():
    # Solver heuristic: higher is closer to victory
    return zone_size(12) * 100

sol.define_game({
    id: "clockwork_dial",
    name: "Clockwork Dial",
    family: "Golf",
    category: "GOLF",
    layout: "radial_clock",
    description: "12 radial clock spokes fanning outward around a central dial.",
    decks: 1,
    tableaus: 12,
    foundations: 1,
    freecells: 0,
    tableau_deal_counts: [3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3],
    tableau_all_face_up: False,
    foundation_starter_card: True,
    stock_deal_mode: "deal_to_foundation",
    stock_deal_count: 1,
    max_redeals: 0,
    demo_seed: 2026,
    on_deal: dial_on_deal,
    can_pick: dial_can_pick,
    can_drop: dial_can_drop,
    eval_heuristic: dial_eval
})
```

### Lifecycle Callbacks

| Callback | Arguments | Purpose |
| :--- | :--- | :--- |
| `on_deal` | `()` | Custom dealing, zone poses, HUD initialization |
| `can_pick` | `(z, i)` | Return `true` if the card/substack at `(z, i)` can be picked |
| `can_drop` | `(from_z, i, to_z)` | Return `true` if moving `(from_z, i..top)` onto `to_z` is legal |
| `on_drop` | `(from_z, i, to_z)` | Optional custom drop mutation (overrides default `move_cards`) |
| `on_stock_click` | `()` | Handle clicking the stock pile / redealing waste |
| `on_turn_end` | `()` | Run after every move (e.g. flip exposed face-down cards, refresh HUD) |
| `get_status` | `()` | Return `"playing"`, `"won"`, or `"lost"` |
| `eval_heuristic` | `()` | Numeric board score guiding Auto-Play, Hints, and Guaranteed Solvable deals |

---

## Undo-Recorded Board Mutations

All board mutations (`move_cards`, `move_cards_bottom`, `extract_card`, `flip_card`, `remove_card`, `spawn_card`, `shuffle_zone`, `set_card_stat`, `add_card_tag`, `remove_card_tag`, `set_stat`, `set_str`, `add_score`) are automatically recorded in SolEngine's atomic undo/redo transaction log and mirrored identically during solver simulation (`is_solver_sim()`).

---

## Procedural Layout Builder & Solvable Deals

For pyramid, Mahjong, constellation, or custom geometric games, build layouts in card units and let the engine auto-fit them into the board safe area:

```python
layout_begin()
layout_from_ascii("""
  . X . X .
  X . X . X
""", 0)
layout_mirror_y()
layout_prune_overlaps(0.15)
layout_apply(0)
```

Use `is_card_blocked(z, i)` / `is_zone_blocked(z)` for automatic 2D planar overlap blocking, and `deal_solvable_pairs(seed, mode)` or `deal_solvable_chain(seed, mode)` for constructive guaranteed-solvable deals.

### Open Card Layouts (`card-layout/1`)

You can also load portable `card-layout/1` JSON blueprints directly into the layout buffer via `layout_load_json(json_str, role_filter)` / `layout_load_file(path, role_filter)` and extract per-pile deal counts with `layout_deal_counts_from_json` / `layout_deal_counts_from_file`. See [CARD_LAYOUT_SPEC.md](../design/CARD_LAYOUT_SPEC.md) for the full format schema.

---

## Dynamic Scene Atmosphere, SFX & HUD Widgets

- **Felt HUD Cards:** Use `set_board_card(...)` with `add_card_row`, `add_card_bar`, `add_card_pill`, `add_card_button`, `set_card_bg`, and `set_card_font_scale` for RPG health/armor/deck counters (as used in *Scoundrel*).
- **Dynamic Lighting, FX & Game SFX:** Script scene atmosphere with `set_light_pos`, `set_accent_lights`, `set_scene_darkness`, `set_gobo_biome`, `set_ambience_layer`, `spawn_fx`, and `define_sfx` / `play_sfx` (or `audio.register_sound` / `audio.play`).
- **Interactive Help Sidebar:** Populate the in-game Help & Zone Highlighting sidebar using the `doc` dict inside `sol.define_game` or via `doc_goal`, `doc_zone`, `doc_meta`, `doc_aliases`, `doc_video`, `doc_stat`, `doc_tag`, and `doc_rule`.
- **Victory Celebrations:** Assign a built-in or custom victory animation via `doc_victory(title, subtitle)`, `doc_victory_anim(id_or_stage)`, and `victory_add_stage({...})` — see [Victory Animations & Choreography](/engine/victory).
- **Series & Multi-Room Runs:** Define multi-game campaigns with `sol.define_series({...})` and persist cross-room state with `get_run_stat` / `set_run_stat` and `request_next_room()`.

For deep engine internals, see [GAME_API_AND_HELP_PIPELINE.md](../pipelines/GAME_API_AND_HELP_PIPELINE.md) and [PROCGEN_SOLITAIRE.md](../design/PROCGEN_SOLITAIRE.md).
