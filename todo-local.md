# Local to-do list
- card style support for Spanish cards. original deck art is cc0: https://en.wikipedia.org/wiki/Spanish-suited_playing_cards
- environmental shadows: subtractive blend mode
- eatsdither; dither shader + procedural library for easy reuse across eatsbits apps
- c header style apis from solengine
- LowPoly War should become default deck. We'll name it as SolEngine, overwriting the existing deck. The existing procedural deck could then become SolEngine Classic. We'll maintain our procedural decks and totally remove the curren SolEngine Classic that bundles binary directly (we should gain a little runtime size from this).
- gist loader (where did it go, we used to have an option in-app)?
- Unsocial Score. Similar to badges in Steam and other platforms, Unsocial Scoring tracks player's use of the engine. Deck config, background choices, etc. Players earn points from being unsocial. Is this worth considering?
- Fix shadows across various scenes.
- Game library: sort-by and a filter drop-down. It's impossible for a user to type on mobile and still use the filtered list like on desktop. We need a better solution for mobile, maybe providing our own built-in keyboard.

- stat cards and badges look terrible in 360p mode and visuals are disparate across higher res and this low res mode. can we based sizes of elements on our monospace font's metrics when in lower res modes?

- Card graphics are drawn on CPU. Could we revise workflow to draw them on GPU instead? Could we hone the workflow so switching card decks/backs is the same as switching background?

- card throwing game

- Settings > Audio: no master mixer, just use first slider for game sounds/foley+sfx
- remove old built-in monospace font entirely
- freecell click to foundation is broken, can't click to move Ace to foundation, it gets moved to free cells instead. Klodike
- stacked card graphics need to account for deck modifiers like 'invert'.

- to make the engine more useful, allow export of seeded layout + move list from auto-play/solver.

## Language and Accessibility

## Fastest, simplest base configuration
We want this engine to load blazing fast for the first time. New users wouldn't see the advanced visuals but they would be treated with a super fast startup. We need to build the defaults for fast startup but still with elegant minimalism.

Needed:
- minimal, simple base deck like https://www.vecteezy.com/vector-art/35358244-minimalist-design-deck-of-poker-playing-cards-full-deck
- suitable minimalist background

We're going with clockwork theme for the engine. So we'll want core assets following that theme.