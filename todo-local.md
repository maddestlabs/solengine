# Local to-do list
- card style support for Spanish cards. original deck art is cc0: https://en.wikipedia.org/wiki/Spanish-suited_playing_cards
- environmental shadows: subtractive blend mode
- eatsdither; dither shader + procedural library for easy reuse across eatsbits apps
- c header style apis from solengine
- Unsocial Score. Similar to badges in Steam and other platforms, Unsocial Scoring tracks player's use of the engine. Deck config, background choices, etc. Players earn points from being unsocial. Is this worth considering?
- Fix shadows across various scenes.
- Game library: sort-by and a filter drop-down. It's impossible for a user to type on mobile and still use the filtered list like on desktop. We need a better solution for mobile, maybe providing our own built-in keyboard.

- stat cards and badges look terrible in 360p mode and visuals are disparate across higher res and this low res mode. can we based sizes of elements on our monospace font's metrics when in lower res modes?

- card throwing game

- to make the engine more useful, allow export of seeded layout + move list from auto-play/solver.

card shaders:
- bloom
- silver liquid chrome
- watercolor
- oil paint

### Auto-play

Auto-play is reused across multiple contexts:
- Show Me: Help tutorials.
- History: Navigation through undo/redo history.
- Solver Auto-play: to show user potential solution.
- Screensaver: Minimal, highly aesthetic mode for sleepy time.
- Auto-finish: we detect when a game is easily solved from player's end and commence with auto-finish fast play if player has enabled auto-finish

How can we best allow configuration of all these use cases independently so that users changing settings for "Show Me" tutorials don't need to again reconfigure it for Screensaver?

## Language and Accessibility

## Fastest, simplest base configuration
We want this engine to load blazing fast for the first time. New users wouldn't see the advanced visuals but they would be treated with a super fast startup. We need to build the defaults for fast startup but still with elegant minimalism.

Needed:
- minimal, simple base deck like https://www.vecteezy.com/vector-art/35358244-minimalist-design-deck-of-poker-playing-cards-full-deck
- suitable minimalist background

We're going with clockwork theme for the engine. So we'll want core assets following that theme.