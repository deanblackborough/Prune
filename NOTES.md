# Notes

What is next. The decisions behind the work, and the reasons for them, are in [DECISIONS.md](DECISIONS.md).

## Next up

Roughly in this order, since each later item leans on something earlier:

1. Player states and state-driven sprites, the first slice of the [events plan](docs/EVENTS_PLAN.md). Each scene type's player reports named states and a sprite is set per state, so the shooter and artillery players can animate too. It reworks built code, including a saved key, so do it before scene file versioning.
2. Behaviour toggles for authored objects.
3. Authored events and event-driven reactions, the rest of the events plan. Each scene type defines its events in code and an Events tab binds them to reactions: a sound first, then screen shake, flash or fade, and a one-shot animation. Spawning an object as a reaction waits for prefabs.
4. Scene layering, rendering and collision. Rendering includes tiling for sprite and sprite sheet objects, controls named "Tile in X" and "Tile in Y", so a platform or wall repeats one sprite across its size instead of stretching it. The background already tiles, so rename its "Repeat X" and "Repeat Y" to match (label, field, saved key, undo label and the background decision in DECISIONS.md), and use the same two names everywhere. The flags belong on the object's render data, not on `SpriteSheetVisual`, because a state's sprite replaces that whole visual at runtime and would reset them.
5. Grouping.
6. Prefabs/templates.
7. Asset browser. Sprite sheets and sound files are the first things that want it.
8. Playable export (native and WebAssembly).

## Build, portability and CI

- A scripted headless run of the app under the sanitizers. It needs a smoke/headless mode or a dummy SDL video driver.
- A `clang-tidy` pass, including `bugprone-unused-return-value`.
- A review pass before each slice is called done and before its PR: work through the [review checklist](docs/REVIEW_CHECKLIST.md), run `/code-review` on the diff, and keep slices small enough to review.

## Medium term, in no particular order

* Background extras: a background colour, a parallax scroll factor, and telling the user when a background image failed to load
* Simplified asset management
* Text extras: runtime-driven text (the live string is runtime state), wrapping and multiple lines, auto-sizing the box, alignment, outline or shadow, more fonts and a per-font minimum size, and fallback fonts and emoji. For camera-anchored objects: corner and edge anchors, and placing them by dragging on the canvas
* Solid letters and words: text where each letter or word is its own game object with collision. Today a text object is one box that can be made solid
* Polished sample scenes, including platformer collectibles and a coin counter. The coin counter needs runtime-driven text and authored events, so build it once with them
* Animation follow-ups: a live preview of the picked sprite playing in the Sprite Sheets panel, renaming a sheet or sprite (rewriting references as one undo step), and telling the author at load time when an object names a sheet or sprite that is not there
* Sprite Sheets panel range overlay: it resolves every frame's cell each preview frame and clips afterwards, so a full-sheet range on a 256 by 256 grid is 65,536 resolutions a frame. Clip first by reusing the grid overlay's visible row and column bounds, intersect them with the range, and derive each visible cell's frame number from its row-major index
* Scene file versioning
* Grid snapping on all tools, with a UI option rather than a setting
* Object locking and protection. Decide first whether an operation is forbidden by the scene concept or locked by the author, and keep those two policies separate
* More robust collision shapes and collision options

## Long term, in no particular order

* Input mapping and rebinding
* Scene settings panel for background colour, music and other scene-wide options (the Background section in the Scene tab would fold in)
* Game UI panels
* Pathfinding support
* Full audio mixer
* Native playable export
* WebAssembly playable export
* Card scene
* Puzzle scene
* Many more scene tools
