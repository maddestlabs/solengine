# Local to-do list
- card style support for Spanish cards. original deck art is cc0: https://en.wikipedia.org/wiki/Spanish-suited_playing_cards
- environmental shadows: subtractive blend mode
- eatsdither; dither shader + procedural library for easy reuse across eatsbits apps
- c header style apis from solengine
- Unsocial Score. Similar to badges in Steam and other platforms, Unsocial Scoring tracks player's use of the engine. Deck config, background choices, etc. Players earn points from being unsocial. Is this worth considering?

- stat cards and badges look terrible in 360p mode and visuals are disparate across higher res and this low res mode. can we based sizes of elements on our monospace font's metrics when in lower res modes?

- onscreen keyboard: add empty/dumb keys to represent unused keys to allow us to keep the shape of a real keyboard, for familiarity

- Accessible in-game timer. Pause timer when window loses focus.

- compute shaders: is there anywhere we can/should be using compute for efficiency and performance?

- user games should be able to use procgen including our procedural layouts.

## Language and Accessibility

## Fastest, simplest base configuration
We want this engine to load blazing fast for the first time. New users wouldn't see the advanced visuals but they would be treated with a super fast startup. We need to build the defaults for fast startup but still with elegant minimalism.

We're going with clockwork theme for the engine. So we'll want core assets following that theme.

We now have 2 implementations relying on Eatscript foundation:
- SolLite: blazing fast, totally minimal web UI
- SolEngine: fast but much more robust and feature-full cross-platform, native and web compatible engine